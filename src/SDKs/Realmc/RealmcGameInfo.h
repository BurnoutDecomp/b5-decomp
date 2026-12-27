#pragma once

// ===========================================================================
// RealmcIface::GameInfo -- a Realmc save/load "game info" record used by the
// X360 memory-card / save-load interface (the RealmcIface family in
// BURNOUT_X360_ARTIST.XEX; sibling to RealmcIface::CardData in RealmcCardData.h
// and the RealmcCore primitives in RealmcCore.h).
//
// This header is the canonical OWNING home for the GameInfo struct and its one
// reconstructed member function:
//
//     RealmcIface::GameInfo::GameInfo  @ 0x82B51940   (ctor from a source blob)
//
// There is no DWARF for this TU, so the SHAPE below is reconstructed purely from the X360
// pseudocode + asm. `Realmc` is a vendor library boundary, so its identifiers (RealmcIface,
// GameInfo) are preserved verbatim per the naming convention.
//
// LAYOUT (from asm -- the ctor memcpy's a 66-byte head from the source then
// zero-stores one u16 and three u32 fields):
//
//   +0x00  maName    -- a 64-byte name/identifier buffer copied wholesale from
//                       the source (part of the 0x42-byte memcpy). Modelled as a
//                       raw byte block (opaque content) rather than fabricated
//                       named members.
//   +0x40  muField40 -- a u16 included in the 0x42-byte copy but immediately
//                       re-zeroed (sth r30, 0x40) -- i.e. always 0 after ctor.
//   +0x44  mThumbnail -- {data,size}; save task callers pass this address to
//                       XenonUtil::SaveFiles and CloseContainer.
//   +0x4C  muField4C -- u32, zero-stored.
//
// The 0x42 (66) byte memcpy spans +0x00..+0x41 (name + the +0x40 u16); the u16
// is then explicitly zeroed, and the three trailing u32s are zero-initialised.
// ===========================================================================

#include <cstddef>
#include "types.hpp"
#include "SDKs/Realmc/RealmcXenonUtil.h" // DataBuffer at +0x44

namespace RealmcIface
{

class GameInfo
{
public:
    // @ 0x82B51940 -- copy a 66-byte head (maName + muField40) from pSource,
    //                 then zero muField40 and the three trailing u32 fields.
    //                 pSource points at a 66-byte source blob.
    explicit GameInfo(const void* pSource);
    // @ 0x82B51990 (unnamed in ARTIST; its only caller is MemcardInterfaceImpl's constructor, 0x82B5230C, which passes
    // the source GameInfo's head, its thumbnail address and its content-area word). No DWARF covers the library.
    GameInfo(const void* pHead, const DataBuffer& rThumbnail, uint32_t luField4C);

    // PROVISIONAL NAME, expanded in SaveTask::Execute: the address is taken before the task's own count is read (0x82B56A14).
    const DataBuffer& GetThumbnail() const { return mThumbnail; }

    uint8_t  maName[64];  // +0x00  64-byte name buffer
    uint16_t muField40;   // +0x40  re-zeroed after the copy
    DataBuffer mThumbnail; // +0x44
    uint32_t muField4C;   // +0x4C
};
// sizeof(GameInfo) == 0x50 (80) bytes.
CGS_STATIC_ASSERT((offsetof(GameInfo, mThumbnail) == 0x44), "ARTIST GameInfo thumbnail offset");
CGS_STATIC_ASSERT((offsetof(GameInfo, muField4C) == 0x4C), "ARTIST GameInfo content-area offset");

} // namespace RealmcIface
