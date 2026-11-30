#include "GameShared/GameClasses/Memory/DataStream/CgsDataStreamCommandPoster.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\memory\\DataStream/CgsDataStreamCommandPoster.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#include <xtl.h>
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"  // CgsCore::MemCpy
#include <ppcintrinsics.h> // native __lwsync

namespace CgsMemory
{
    // ARTIST 82869E1C..34 and 82869EC4..D4 use signed 32-bit remainders for the
    // pointer checks. 8286A078..8C clears the packed status with the SDK atomic.
    void DataStreamCommandPoster::Construct(void* lpCommandBuffer, s32 liCommandBufferSize,
                                            s32 liCommandSize, s32 liInitialCommandCount,
                                            void* lpDataBuffer, s32 liDataBufferSize,
                                            s32 liInitialDataBufferUsed)
    {
        CGS_ASSERT_STREAM_AT((reinterpret_cast<intptr_t>(lpCommandBuffer) % 128) == 0,
                   "Command buffer MUST be on a 128 byte boundary\n", CGS_ARTIST_FILE, 48);
        CGS_ASSERT_STREAM_AT((reinterpret_cast<intptr_t>(lpDataBuffer) % 128) == 0,
                   "Data buffer MUST be on a 128 byte boundary\n", CGS_ARTIST_FILE, 49);
        CGS_ASSERT_STREAM_AT((liCommandBufferSize % 128) == 0,
                   "Command buffer MUST be a multiple of 128 bytes\n", CGS_ARTIST_FILE, 50);
        CGS_ASSERT_STREAM_AT((liDataBufferSize % 128) == 0,
                   "Data buffer MUST be a multiple of 128 bytes\n", CGS_ARTIST_FILE, 51);
        CGS_ASSERT_STREAM_AT((liCommandSize % 16) == 0,
                   "Command size MUST be a multiple of 16 bytes\n", CGS_ARTIST_FILE, 52);

        mbStreaming = false;
        mEncodedStatus.SetValue(0);

        mpcCommandBuffer = static_cast<char*>(lpCommandBuffer);
        miCommandBufferSize = liCommandBufferSize;
        miCommandSize = liCommandSize;
        miNumCommands = liInitialCommandCount;
        miMaxCommands = liCommandBufferSize / liCommandSize;
        mpcDataBuffer = static_cast<char*>(lpDataBuffer);
        miDataBufferSize = liDataBufferSize;
        miDataBufferUsed = liInitialDataBufferUsed;
    }

    // ARTIST 82867BE8 fences before reading the opening flag and worker count.
    void DataStreamCommandPoster::End()
    {
        // ARTIST 82867BF8 emits the native lightweight barrier.
        __lwsync();

        CGS_ASSERT_STREAM_AT(mbStreaming, "Not streaming\n", CGS_ARTIST_FILE, 130);

        const u64 luStatus = GetEncodedStatus();
        u8 lucNumUsers;
        u32 luNextCommand;
        DecodeStatus(luStatus, &lucNumUsers, &luNextCommand);
        lucNumUsers &= KU_NUM_USERS_MAX;
        CGS_ASSERT_STREAM_AT(lucNumUsers == 0,
                             "Attempted to end stream while " << static_cast<s32>(lucNumUsers) << " users connected\n",
                            CGS_ARTIST_FILE, 137);

        mbStreaming = false;
    }

    // X360 0x82867D28.
    // Synchronously appends one command record. Asserts that streaming has not yet
    // begun and that there is still room (miNumCommands < miMaxCommands), then block-
    // copies miCommandSize bytes from lpCommand into slot miNumCommands of the command
    // buffer, bumps and returns the new command count.
    //
    // Asm member accesses: *(this+40)=mbStreaming, *(this+20)=miNumCommands,
    // *(this+24)=miMaxCommands, *(this+16)=miCommandSize, *(this+8)=mpcCommandBuffer.
    // XMemCpy(dest = miNumCommands*miCommandSize + mpcCommandBuffer, src = lpCommand,
    // count = miCommandSize); result = ++miNumCommands.
    s32 DataStreamCommandPoster::AddCommand(void* lpCommand)
    {
        // Two X360 assert tripwires (fire-on-failure), in store order.
        CGS_ASSERT_STREAM_AT(!mbStreaming, "Streaming has already begun so can't syncronously add commands\n", CGS_ARTIST_FILE, 199);
        CGS_ASSERT_STREAM_AT(miNumCommands < miMaxCommands, "No space for more commands\n", CGS_ARTIST_FILE, 200);

        CgsCore::MemCpy(mpcCommandBuffer + miNumCommands * miCommandSize,
                    lpCommand,
                    static_cast<size_t>(miCommandSize));

        return ++miNumCommands;
    }

    // X360 0x82867E60.
    // Reserves one command slot without copying any payload: asserts not-streaming,
    // room remaining, and a non-NULL out pointer, then writes the slot address
    // (miCommandSize*miNumCommands + mpcCommandBuffer) through lppOutBuffer, bumps and
    // returns the new command count.
    //
    // Asm member accesses match AddCommand; the slot address is computed
    // miCommandSize*miNumCommands + mpcCommandBuffer (multiply operand order swapped
    // vs AddCommand, same product) and stored to *lppOutBuffer; result = ++miNumCommands.
    s32 DataStreamCommandPoster::AllocateCommand(void** lppOutBuffer)
    {
        // Three X360 assert tripwires (fire-on-failure), in store order.
        CGS_ASSERT_STREAM_AT(!mbStreaming, "Streaming has already begun so can't synchronously add commands\n", CGS_ARTIST_FILE, 242);

        CGS_ASSERT_STREAM_AT(miNumCommands < miMaxCommands, "No space for more commands\n", CGS_ARTIST_FILE, 243);

        CGS_ASSERT_STREAM_AT(lppOutBuffer != 0, "lppOutBuffer is NULL\n", CGS_ARTIST_FILE, 244);


        *lppOutBuffer = mpcCommandBuffer + miCommandSize * miNumCommands;

        return ++miNumCommands;
    }

    // ARTIST 82867AE8..82867BE0. Publish the streaming flag, clear the
    // encoded status with the original compare/exchange retry, then release
    // the stream through the native lwsync at 82867BD8.
    void DataStreamCommandPoster::Begin()
    {
        CGS_ASSERT_STREAM_AT(!mbStreaming, "Already streaming\n", CGS_ARTIST_FILE, 94);
        mbStreaming = true;
        for (;;)
        {
            const u64 luStatus = GetEncodedStatus();
            if (mEncodedStatus.SetValueConditional(0, luStatus))
                break;
        }
        __lwsync();
    }

    // X360 0x82867790.
    // Returns the packed 64-bit status word, but only while streaming is in progress:
    // asserts mbStreaming (offset 40) is set, then loads and returns the raw 64-bit
    // value at offset 0 (mEncodedStatus).
    //
    // Asm: lbz r11,0x28(this)=mbStreaming; on zero, fire the assert; then
    // ld r3,0(this)=mEncodedStatus and return it.
    u64 DataStreamCommandPoster::GetEncodedStatus() const
    {
        CGS_ASSERT_STREAM_AT(mbStreaming, "Encoded status is only valid during stream\n", "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\memory\\datastream\\CgsDataStreamCommandPoster.h", 175);


        return mEncodedStatus.GetValue();
    }
}

#undef CGS_ARTIST_FILE
