#include "GameSource/Replays/BrnReplayBaseSerialiser.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\replays\\BrnReplayBaseSerialiserDataFunctions.h"
#include "GameSource/Replays/BrnReplayShared.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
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

        // DWARF BrnReplayBaseSerialiser.cpp:47 lists CgsCore::StrCpy: the name copy is the header-inline
        // StrCpy(dest, 32, source) with its CgsStringUtils.h:65 assert (ARTIST 0x8264C2D8..0x8264C438 inlines it,
        // and keeps no assert on the literal's copy 0x8264C444).
        if (lpcName != 0)
        {
            CgsCore::StrCpy(macName, KI_MAX_NAME_LENGTH, lpcName);
        }
        else
        {
            CgsCore::StrCpy(macName, KI_MAX_NAME_LENGTH, "<NoName>");
        }
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNREPLAYBASESERIALISER_FILE
