#pragma once

// ===========================================================================
// EATech Apt -- the saved-input playback state.
//
// One object at ARTIST 0x8324D7F0 (AptUpdateReplaySavedInputs keeps its address in r31, 0x82B0D7FC, and reads every
// member through it). The PS3 symbol is `gSIPlayback`; the type and member names are not recovered. PS3
// AptDebugPlaySavedInputs 0xF19764 sets the stream, the read position, the size and the frame.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "types.hpp"

struct AptSavedInputPlayback
{
    const u8* pStream;    // +0x00  non-null while a recorded session replays
    const u8* pCurrent;   // +0x04  the next record
    s32       nSize;      // +0x08  the stream's size in bytes
    s32       mnUnknown0C;
    u32       nFrame;     // +0x10  the replay's frame, which the records' stamps are compared with
};

extern AptSavedInputPlayback gSIPlayback;   // ARTIST 0x8324D7F0 (AptGlobals.cpp)
