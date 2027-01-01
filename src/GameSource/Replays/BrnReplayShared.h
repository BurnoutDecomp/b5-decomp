#pragma once

// MINIMAL SLICE of the BrnReplays shared replay enums/constants.
// DWARF home: GameSource/Replays/BrnReplayShared.h:96.
//
// Carries just the ESerialiserId enum needed by BaseSerialiser::GetId() and the
// RequestInterface TU. The full set of replay shared constants (stream buffer
// sizes, frunk counts, ESerialiserContext, etc.) is reconstructed by the replay
// shared TU -- GROW this canonical home additively when that lands; do NOT fork it.

#include "types.hpp"

namespace BrnReplays
{
    // DWARF BrnReplayShared.h:142: the seconds an action replay starts before its marker (ARTIST 0x8209D934).
    const f32 KF_REPLAY_START_TIME = 15.0f;

    // DWARF: BrnReplayShared.h:97
    //
    // X360-vs-DWARF discrepancy (X360 asm wins): E_ID_COUNT == 5 (five named ids below). The X360
    // build's RequestInterface range-asserts serialiser ids against ELEVEN (RegisterSerialiser
    // @0x821F34A0: `cmpwi r11, 0xB`) and its Append loop runs 11 times -- so E_ID_COUNT == 11 on
    // X360. The six ids between E_ID_GAME_MODULE and E_ID_COUNT are X360 additions that are NOT
    // named in any recovered source; they are left as HONEST unnamed gaps
    // (E_ID_X360_RESERVED_5..10) rather than fabricated as X360 fact.
    enum ESerialiserId
    {
        E_ID_RACECAR_ENTITY  = 0,
        E_ID_RACECAR_DEBUG   = 1,
        E_ID_DEBUG_DRAW      = 2,
        E_ID_DIRECTOR_BRIDGE = 3,
        E_ID_GAME_MODULE     = 4,

        // --- unnamed X360-only ids (names unrecovered; presence is asm fact) ---
        E_ID_X360_RESERVED_5  = 5,
        E_ID_X360_RESERVED_6  = 6,
        E_ID_X360_RESERVED_7  = 7,
        E_ID_X360_RESERVED_8  = 8,
        E_ID_X360_RESERVED_9  = 9,
        E_ID_X360_RESERVED_10 = 10,

        E_ID_COUNT = 11, // X360 (reference: 5)
    };

    // DWARF: BrnReplayShared.h:57. The replay-time vs debug-time context a
    // serialiser runs in.
    enum ESerialiserContext
    {
        E_CONTEXT_NORMAL = 0,
        E_CONTEXT_DEBUG  = 1,
        E_CONTEXT_COUNT  = 2,
    };

    // DWARF: BrnReplayShared.h:135-150. Replay stream sizing constants. GROW this set as more
    // replay TUs land. KI_MAX_FRUNKS is the size of the WriteStream/ReadStream frunk-index ring --
    // the X360 InvalidateFrunksAhead @0x8264D190 wraps its ring cursor with `i % 1800`, matching
    // this value.
    static const s32 KI_MAX_FRUNKS = 1800; // BrnReplayShared.h:138

    // Every PS3 unit declares this name (DWARF, 34 compile units). ARTIST keeps the text only where a function that reads it is parsed
    // (StreamHeader's Clear, which BrnGameModule.hpp brings in), at the place of this declaration: 0x820BA3E8 in the traffic unit, none in
    // the second traffic unit.
    static const char KAC_STREAM_MAGIC_NUMBER[8] = "REPLAY "; // BrnReplayShared.h:148, ARTIST 0x8208F8A4
}
