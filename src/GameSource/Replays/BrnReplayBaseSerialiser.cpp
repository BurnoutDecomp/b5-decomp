#include "GameSource/Replays/BrnReplayBaseSerialiser.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\replays\\BrnReplayBaseSerialiserDataFunctions.h"
#include "GameSource/Replays/BrnReplayShared.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#define CGS_ARTIST_BRNREPLAYBASESERIALISER_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\replays\\BrnReplayBaseSerialiser.h"
#include <cstring>
#include <cstddef>  // offsetof

// Reconstructed from BURNOUT_X360_ARTIST.XEX (BrnReplays::BaseSerialiser).
//
//   IsPlaying    @ 0x821F3440 : mode in {PLAYING_PREPARING, PLAYING, PLAYING_STALLED}
//   IsRecording  @ 0x821F3470 : mode in {RECORDING_PREPARING, RECORDING, RECORDING_STALLED}
//   Lock         @ 0x823A6718 : assert !mbLocked, then set mbLocked
//   Unlock       @ 0x823A67C0 : assert  mbLocked, then clear mbLocked
//   SetMode      @ 0x8264B0F8 : assert  mbLocked, then store new mode
//   Read         @ 0x8264C188 : assert playing+locked+buffer+space, memcpy out, advance read cursor
//   Write        @ 0x8264C050 : assert recording+locked+buffer+space, memcpy in (only while
//                               E_MODE_RECORDING), advance used cursor
//
// The asserts' file/line in the X360 strings point at BrnReplayBaseSerialiser.h
// (Lock/Unlock/SetMode) and BrnReplayBaseSerialiserDataFunctions.h (Read/Write);
// CGS_ASSERT records this file's __FILE__/__LINE__, which is the project-faithful
// equivalent (the messages are preserved verbatim).

namespace BrnReplays
{
    // @ 0x823A6718
    // Take the buffer lock. Asserts the serialiser is not already locked, then
    // raises mbLocked. Returns true (the X360 body always returns 1).
    bool BaseSerialiser::Lock()
    {
        CGS_ASSERT_STREAM_AT(!mbLocked, "Already locked\n", CGS_ARTIST_BRNREPLAYBASESERIALISER_FILE, 342);

        mbLocked = true;
        return true;
    }

    // @ 0x823A67C0
    // Release the buffer lock. Asserts the serialiser is currently locked, then
    // clears mbLocked. Returns true (the X360 body always returns 1).
    bool BaseSerialiser::Unlock()
    {
        CGS_ASSERT_STREAM_AT(mbLocked, "Not locked\n", CGS_ARTIST_BRNREPLAYBASESERIALISER_FILE, 350);

        mbLocked = false;
        return true;
    }

    // @ 0x8264B0F8
    // Change the serialiser mode. Mode may only be changed while the buffer is
    // locked.
    void BaseSerialiser::SetMode(EMode leMode)
    {
        CGS_ASSERT_STREAM_AT(mbLocked, "Can not change mode while not locked\n", CGS_ARTIST_BRNREPLAYBASESERIALISER_FILE, 364);

        meMode = leMode;
    }

    // @ 0x8264C188
    // Pop liSize bytes off the playback buffer into lpData. Validates that the
    // serialiser is playing, locked, has an allocated buffer, and holds enough
    // unread data; copies from mpBuffer + miBufferRead and advances the read
    // cursor. Returns the number of bytes read.
    s32 BaseSerialiser::Read(void* lpData, s32 liSize)
    {
        CGS_ASSERT_AT(meMode == E_MODE_PLAYING,
            "Not playing\n", CGS_ARTIST_FILE, 173 /* ARTIST 0x8264C1BC */);
        CGS_ASSERT_AT(mbLocked,
            "Not locked\n", CGS_ARTIST_FILE, 174 /* ARTIST 0x8264C1E4 */);
        CGS_ASSERT_AT(mpBuffer != 0,
            "Buffer not allocated\n",
                CGS_ARTIST_FILE, 175 /* ARTIST 0x8264C20C */);

        CGS_ASSERT_AT(miBufferUsed - miBufferRead >= liSize,
            "Not enough data in buffer\n",
                CGS_ARTIST_FILE, 176 /* ARTIST 0x8264C23C */);


        std::memcpy(lpData,
                    static_cast<u8*>(mpBuffer) + miBufferRead,
                    liSize);
        miBufferRead += liSize;
        return liSize;
    }

    // @ 0x8264C050
    // Append liSize bytes from lpData to the record buffer. Validates that the
    // serialiser is recording, locked, has an allocated buffer, and holds enough
    // free space. The bytes are only actually committed (and the used cursor
    // advanced) while meMode == E_MODE_RECORDING; in the other recording
    // sub-states the call validates but writes nothing and returns 0.
    s32 BaseSerialiser::Write(const void* lpData, s32 liSize)
    {
        CGS_ASSERT_AT(IsRecording(),
            "Not recording\n", CGS_ARTIST_FILE, 132 /* ARTIST 0x8264C0A8 */);
        CGS_ASSERT_AT(mbLocked,
            "Not locked\n", CGS_ARTIST_FILE, 133 /* ARTIST 0x8264C0D0 */);
        CGS_ASSERT_AT(mpBuffer != 0,
            "Buffer not allocated\n", CGS_ARTIST_FILE, 134 /* ARTIST 0x8264C0F8 */);
        CGS_ASSERT_AT(miBufferSize - miBufferUsed >= liSize,
            "Not enough space in buffer\n", CGS_ARTIST_FILE, 135 /* ARTIST 0x8264C128 */);

        if (meMode == E_MODE_RECORDING)
        {
            std::memcpy(static_cast<u8*>(mpBuffer) + miBufferUsed,
                        lpData,
                        liSize);
            miBufferUsed += liSize;
            return liSize;
        }

        return 0;
    }

    // Read(uint8_t&) @ 0x8264FCF0. The 1-byte read primitive: same four guards as the block read
    // (streamed, lines 247 / 248 / 249 / 251 of BrnReplayBaseSerialiserDataFunctions.h), with the
    // space test an unsigned compare against sizeof(u8) (ARTIST 0x8264FE60: cmplwi); then one byte is
    // popped from the playback buffer at the read cursor and the cursor advances. Returns 1 (the byte
    // count), unconditionally -- unlike the write there is no mode gate on the copy itself, because
    // the "Not playing" assert already pinned the mode.
    s32 BaseSerialiser::Read(u8& liIntValue)
    {
        CGS_ASSERT_STREAM_AT(meMode == E_MODE_PLAYING, "Not playing\n", CGS_ARTIST_FILE, 247);
        CGS_ASSERT_STREAM_AT(mbLocked, "Not locked\n", CGS_ARTIST_FILE, 248);
        CGS_ASSERT_STREAM_AT(mpBuffer != 0, "Buffer not allocated\n", CGS_ARTIST_FILE, 249);
        CGS_ASSERT_STREAM_AT(static_cast<u32>(miBufferUsed - miBufferRead) >= sizeof(u8),
                             "Not enough data in buffer\n", CGS_ARTIST_FILE, 251);

        liIntValue = static_cast<const u8*>(mpBuffer)[miBufferRead];
        ++miBufferRead;
        return 1;
    }

    // Write(const uint8_t&) @ 0x8264FBC8 (DWARF BrnReplayBaseSerialiserDataFunctions.h:106, parameter
    // liIntValue), the record mirror of Read(u8&). Same four guards as the block write (plain asserts,
    // lines 207..210); the byte is only committed (and the used cursor advanced) while meMode is exactly
    // E_MODE_RECORDING -- in the other two recording sub-states the call validates, writes nothing and
    // returns 0.
    s32 BaseSerialiser::Write(const u8& liIntValue)
    {
        CGS_ASSERT_AT(IsRecording(), "Not recording\n", CGS_ARTIST_FILE, 207);
        CGS_ASSERT_AT(mbLocked, "Not locked\n", CGS_ARTIST_FILE, 208);
        CGS_ASSERT_AT(mpBuffer != 0, "Buffer not allocated\n", CGS_ARTIST_FILE, 209);
        CGS_ASSERT_AT(static_cast<u32>(miBufferSize - miBufferUsed) >= sizeof(u8),
                      "Not enough space in buffer\n", CGS_ARTIST_FILE, 210);

        if (meMode == E_MODE_RECORDING)
        {
            static_cast<u8*>(mpBuffer)[miBufferUsed] = liIntValue;
            ++miBufferUsed;
            return 1;
        }

        return 0;
    }

    // Read(float32_t&) @ 0x82650130. The float read primitive: the read cursor is rounded up to 4
    // bytes first (the guards, streamed lines 325 / 326 / 327 / 329, test the space left after the
    // rounding) and the value is read in the native PPC representation. Returns the bytes consumed
    // including the alignment.
    s32 BaseSerialiser::Read(f32& lfFloatValue)
    {
        CGS_ASSERT_STREAM_AT(meMode == E_MODE_PLAYING, "Not playing\n", CGS_ARTIST_FILE, 325);
        CGS_ASSERT_STREAM_AT(mbLocked, "Not locked\n", CGS_ARTIST_FILE, 326);
        CGS_ASSERT_STREAM_AT(mpBuffer != 0, "Buffer not allocated\n", CGS_ARTIST_FILE, 327);
        CGS_ASSERT_STREAM_AT(static_cast<u32>(miBufferSize - ((miBufferRead + 3) & ~3)) >= sizeof(f32),
                             "Not enough data in buffer\n", CGS_ARTIST_FILE, 329);

        const s32 liOld = miBufferRead;
        miBufferRead = (miBufferRead + 3) & ~3;
        lfFloatValue = *reinterpret_cast<const f32*>(static_cast<const u8*>(mpBuffer) + miBufferRead);
        miBufferRead += 4;
        return miBufferRead - liOld;
    }

    // Write(const float32_t&) @ 0x8264FEE8 (DWARF h:169, parameter lfFloatValue); the guards (streamed,
    // lines 281..284) run even for recording preparing / stalled.
    s32 BaseSerialiser::Write(const f32& lfFloatValue)
    {
        CGS_ASSERT_STREAM_AT(IsRecording(), "Not recording\n", CGS_ARTIST_FILE, 281);
        CGS_ASSERT_STREAM_AT(mbLocked, "Not locked\n", CGS_ARTIST_FILE, 282);
        CGS_ASSERT_STREAM_AT(mpBuffer != 0, "Buffer not allocated\n", CGS_ARTIST_FILE, 283);
        CGS_ASSERT_STREAM_AT(static_cast<u32>(miBufferSize - ((miBufferUsed + 3) & ~3)) >= sizeof(f32),
                             "Not enough space in buffer\n", CGS_ARTIST_FILE, 284);

        if (meMode == E_MODE_RECORDING)
        {
            const s32 liOld = miBufferUsed;
            miBufferUsed = (miBufferUsed + 3) & ~3;
            *reinterpret_cast<f32*>(static_cast<u8*>(mpBuffer) + miBufferUsed) = lfFloatValue;
            miBufferUsed += 4;
            return miBufferUsed - liOld;
        }
        return 0;
    }

    // @ 0x8264C470
    // Mode-directed serialise dispatch. The X360 body switches on meMode (read at
    // *this+0): in E_MODE_RECORDING it tail-calls Write(buffer, size); in
    // E_MODE_PLAYING it tail-calls Read(buffer, size); any other mode returns 0
    // without touching the buffer. The compares are against the exact RECORDING(2)
    // and PLAYING(5) modes -- the prepare/stalled sub-states do NOT serialise here.
    // (Both branches are tail-calls that leave the buffer/size arg registers
    // untouched, so the same lpBuffer/liSize pass straight through.)
    s32 BaseSerialiser::Serialise(void* lpBuffer, s32 liSize)
    {
        if (meMode == E_MODE_RECORDING)
            return Write(lpBuffer, liSize);

        if (meMode == E_MODE_PLAYING)
            return Read(lpBuffer, liSize);

        return 0;
    }

    // -------- explicit instantiations (force the out-of-line emission the X360 ARTIST build
    //          produced for each queue capacity; generic bodies live in the header) --------
    //   ReadVariableQueue<13312,16>  @ 0x82653A60 (DirectorBridgeSerialiser::SerialiseGameActionQueue)
    //   ReadVariableQueue<512,16>    @ 0x82656CF0 (SoundSerialiser::Read)
    //   WriteVariableQueue<13312,16> @ 0x826539B8 (DirectorBridgeSerialiser::SerialiseGameActionQueue)
    //   WriteVariableQueue<512,16>   @ 0x82656D78 (SoundSerialiser::Write, call at 0x8265BE50)
    template void BaseSerialiser::ReadVariableQueue<13312, 16>(CgsModule::VariableEventQueue<13312, 16>*);
    template void BaseSerialiser::ReadVariableQueue<512, 16>(CgsModule::VariableEventQueue<512, 16>*);
    template void BaseSerialiser::WriteVariableQueue<13312, 16>(const CgsModule::VariableEventQueue<13312, 16>*);
    template void BaseSerialiser::WriteVariableQueue<512, 16>(const CgsModule::VariableEventQueue<512, 16>*);

    // @ 0x8264C280 -- the shared leaf-serialiser initialiser: stamp the id/context
    // and buffer sizes, initialize the written state and latch the skip flag.
    // The original inlined name-copy guard reports length>=32, then continues
    // the complete terminator copy if the assertion returns. X360 stores, by
    // name: meId = leId (+0x28) / meContext = leContext (+0x2C) -- the second
    // parameter feeds the CONTEXT word, not the mode; meMode / mbLocked / mpBuffer /
    // miBufferUsed / miBufferRead / mpStaticBuffer / mbIsKeyFrame all zeroed;
    // miBufferSize / miStaticBufferSize from the args.
    //
    // ⭐ [2026-08-18 CORRECTED, wave Q round 2 -- a real misrouted store.] This body used to end
    // the flag with `mbAllowStreaming = (liFlag != 0)`, its own banner conceding "the flag byte
    // lands at X360 +0x5B ... modelled mbAllowStreaming; the header's documented +0x5A is the
    // known X360-extension tail drift". +0x5A/+0x5B are now BOTH named members, so the modelling
    // is over: I disassembled Construct headless (it has no per-address JSON export; extent
    // 0x8264C280..0x8264C470) and its store is `stb r9, 0x5B(r31)` at 0x8264C2C8. The 6th
    // argument therefore feeds mbSkipModuleSerialise, NOT mbAllowStreaming -- and that is the
    // byte PropEntityModule::ReplayPreSceneUpdate @0x822EF924 and ::PostPhysicsUpdate
    // @0x823034B0 read to skip their serialiser Read/Write. Leaving it on +0x5A would have left
    // the real gate uninitialised.
    //
    // ⭐ FAITHFUL OMISSION, measured: Construct's fourteen stores are +0x28, +0x2C, +0x08, +0x0C,
    // +0x10, +0x20, +0x24, +0x00, +0x04, +0x14, +0x50, +0x5B, +0x18, +0x1C (plus the name copy
    // into +0x30). It does NOT touch mfTime (+0x54), mbDataReady (+0x58), mbDataRestored (+0x59)
    // or mbAllowStreaming (+0x5A) -- so this body does not either. Do not "tidy" them to false:
    // adding an initialiser the console does not have is exactly the kind of invented behaviour
    // this project fails a TU for. (mbDataReady / mbDataRestored are written by the owning module
    // before anything reads them; see BaseSerialiser::SetDataReady / SetDataRestored.)
    //
    // No constructor return value is consumed; DWARF declares void.
    void BaseSerialiser::Construct(ESerialiserId leId, ESerialiserContext leContext,
                                   s32 liBufferSize, s32 liStaticBufferSize,
                                   const char* lpcName, bool lbSkipModuleSerialise)
    {
        CGS_STATIC_ASSERT((sizeof(BaseSerialiser) == 0x5C), "ARTIST BaseSerialiser extent");
        CGS_STATIC_ASSERT((__alignof(BaseSerialiser) == 4), "native BaseSerialiser alignment");
        CGS_STATIC_ASSERT((offsetof(BaseSerialiser, maX360Extension18) == 0x18), "ARTIST first Xbox word");
        CGS_STATIC_ASSERT((offsetof(BaseSerialiser, maX360Extension18) + sizeof(u32) == 0x1C), "ARTIST second Xbox word");
        CGS_STATIC_ASSERT((sizeof(maX360Extension18) == 8), "two native word stores");
        CGS_STATIC_ASSERT((offsetof(BaseSerialiser, mpStaticBuffer) == 0x20), "ARTIST static buffer pointer");
        CGS_STATIC_ASSERT((offsetof(BaseSerialiser, mbSkipModuleSerialise) == 0x5B), "ARTIST skip byte");

        meId                  = leId;
        meContext             = leContext;
        mpBuffer              = 0;
        miBufferSize          = liBufferSize;
        miBufferUsed          = 0;
        mpStaticBuffer        = 0;
        miStaticBufferSize    = liStaticBufferSize;
        meMode                = E_MODE_IDLE;
        mbLocked              = false;
        miBufferRead          = 0;
        mbIsKeyFrame          = false;
        mbSkipModuleSerialise = lbSkipModuleSerialise;
        maX360Extension18[0]   = 0;
        maX360Extension18[1]   = 0;

        if (lpcName)
        {
            const char* lpcEnd = lpcName;
            while (*lpcEnd)
                ++lpcEnd;
            const u32 luLength = static_cast<u32>(lpcEnd - lpcName);
            if (luLength >= static_cast<u32>(KI_MAX_NAME_LENGTH))
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::StrStream lStream(CgsDev::Assert::gpcMessageBuffer,
                                          CgsDev::Assert::giMessageBufferSize);
                lStream << "String " << lpcName << " is too long. Buffer size = "
                        << static_cast<u32>(KI_MAX_NAME_LENGTH)
                        << ", string length = " << luLength << "\n";
                CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                    CGS_ASSERT_LOCATION("..\\..\\..\\GameShared\\GameClasses\\Core/CgsStringUtils.h", 65));
                CgsDev::Assert::EndAssert();
            }
        }

        const char* lpcSource = lpcName ? lpcName : "<NoName>";
        char* lpcDestination = macName;
        do
        {
            *lpcDestination++ = *lpcSource;
        }
        while (*lpcSource++);
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNREPLAYBASESERIALISER_FILE
