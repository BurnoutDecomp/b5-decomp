#pragma once

#include "types.hpp"

// AS member index (200 and up, SpriteMembersIndex) -> clip event bit; -1 has none. ARTIST 0x82143BA8, 19 entries.
// File-local: AptCIH::objectMemberSet reaches it from the address of its own "this" literal (0x82B0A944 / 0x82B0A94C),
// which the compiler does only for an object no other unit can replace.
static const int32_t gAptMemberIndexToEventBit[] = {
    /* 200 onData           */ 0x00000100,
    /* 201 onDragOut        */ 0x00010000,
    /* 202 onDragOver       */ 0x00008000,
    /* 203 onEnterFrame     */ 0x00000002,
    /* 204 onKeyDown        */ 0x00000040,
    /* 205 onKeyUp          */ 0x00000080,
    /* 206 onKillFocus      */ -1,
    /* 207 onLoad           */ 0x00000001,
    /* 208 onMouseDown      */ 0x00000010,
    /* 209 onMouseMove      */ 0x00000008,
    /* 210 onMouseUp        */ 0x00000020,
    /* 211 onPress          */ 0x00000400,
    /* 212 onRelease        */ 0x00000800,
    /* 213 onReleaseOutside */ 0x00001000,
    /* 214 onRollOut        */ 0x00004000,
    /* 215 onRollOver       */ 0x00002000,
    /* 216 onSetFocus       */ -1,
    /* 217 onUnload         */ 0x00000004,
    /* 218 onMouseWheel     */ 0x00080000,
};
