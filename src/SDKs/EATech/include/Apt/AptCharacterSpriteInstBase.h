#pragma once

// ===========================================================================
// EATech Apt -- AptCharacterSpriteInstBase: the base of the sprite/movie-clip
// character instances.
//
// A character of type 5 (the Flash sprite / movie-clip) gets one of these from
// AptCharacterInst::CreateCharacterInst (@0x82AFFF70: `if (mnType == 5)` ->
// Allocate(36) -> AptCharacterSpriteInstBase::AptCharacterSpriteInstBase). It is
// the shared base for the concrete sprite instances -- AptCharacterSpriteInst and
// AptCharacterAnimationInst both derive from it and chain to its ctor/dtor.
//
// It extends the render-spine instance AptCharacterInst (AptCIH -> AptCharacterInst
// -> AptRenderItem) with the movie-clip's own per-instance state: a pending
// goto-frame, the packed clip-event/state flags word, and the embedded child
// display list (AptDisplayList) the clip places its sub-characters into. Its ctor
// also brings up the instance's property hash (the base mpProperties slot) and
// wires that hash's __proto__ to the registered sprite class's prototype.
//
// NO LegacySrc source and NO DecFIGS DWARF exist for this class (only forward
// declarations survive in the LegacySrc reference). SHAPE + BODIES are therefore
// reconstructed STRICTLY from the X360 ARTIST.XEX (the authoritative spine), like
// the sibling X360-only Apt classes (AptCIHNone / AptPseudoDisplayList):
//     AptCharacterSpriteInstBase::AptCharacterSpriteInstBase  @ 0x82AFF820
//     AptCharacterSpriteInstBase::~AptCharacterSpriteInstBase @ 0x82AFF910
//     AptCharacterSpriteInstBase::PreDestroy                  @ 0x82AFE9E8
//     AptCharacterSpriteInstBase::HasClipAction               @ 0x82AD50B8
//     AptCharacterSpriteInstBase::SetClipAction               @ 0x82AD5080
//     AptCharacterSpriteInstBase::RemoveClipAction            @ 0x82AD5098
//     AptCharacterSpriteInstBase::SetCreatedDynamic           @ 0x82AE4438
//     AptCharacterSpriteInstBase::`vector deleting destructor'@ 0x82B00110 (thunk -- dropped)
//
// LAYOUT (sizeof = 36 / 0x24, pinned by CreateCharacterInst's Allocate(36) and
// AptCharacterSpriteInst::`scalar deleting destructor''s Deallocate(.,36)):
//   AptCharacterInst base ......... 16 bytes (vtable + mpRenderItem + mTypeFlags +
//                                             mpProperties) -- the ctor fills the
//                                             inherited mpProperties slot itself.
//   +0x10  mnGotoFrame      int32  pending goto-frame target; the ctor sets it to
//                                  -1 (no pending goto). [role inferred from the
//                                  -1 sentinel + the sprite/movie-clip context;
//                                  not read within this TU's eight functions.]
//   +0x14  mnClipActionFlags u32   packed (x64 truth, B4 bitfield order): the LOW
//                                  24 bits are the AS clip-event-handler mask
//                                  (Has/Set/RemoveClipAction; x64 HasClipAction
//                                  sign-extends `(v<<8)>>8`); bit 24 = bJustLoaded,
//                                  bit 25 = bIsPlaying, bits 26-27 = nIsCustomControl.
//                                  Ctor seeds 0x03000000 (justLoaded|isPlaying).
//                                  (The old high-24/low-byte-0xC0 form was the X360
//                                  big-endian allocation order.)
//   +0x18  mpClipEventHandlers  ptr  the registered clip-event-handler list (null-
//                                  init). RECONCILED from int32 mnCurrentFrame: the
//                                  slot is only ever zero-initialised, never read as a
//                                  frame, and AptDisplayList::_addToSetCaches walks it
//                                  as the handler-list pointer.
//   +0x1C  mDisplayList     AptDisplayList  the child display list (4 bytes), the
//                                  ctor default-constructs it (pool head node).
//   +0x20  mnLastActionFrame int32 frame bookkeeping; the ctor zeroes it. [role
//                                  inferred; only zero-initialised here.]
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include <cstddef>   // offsetof (_AssertLayout)
#include "SDKs/EATech/include/Apt/AptExport.h"
#include "types.hpp"
#include "SDKs/EATech/include/Apt/AptActionBlock.h"

#include "SDKs/EATech/include/Apt/AptCharacterInst.h"   // AptCharacterInst base
#include "SDKs/EATech/include/Apt/AptDisplayList.h"      // embedded child display list (by value)

// One registered AS clip-event handler. This IS the serialised clipActions record
// from the place command's clipActions block (the placement stores the block pointer
// into mpClipEventHandlers): console 12-byte {mask, keyId, streamPtr}; GUIAPT64
// stride-16 with the 8-byte relocated+parsed action-stream pointer at +0x08 (the
// exact records AptMovie::resolve64 case-3 relocates + _parseStream parses).
// queueClipEvents scans the masks and enqueues the embedded action block
// as the action's event-stream slot; RunActions dereferences it at drain time.
struct AptClipEventHandler
{
    uint32_t mnEventFlags;                 // +0x00  packed event mask (tested & 0x201C7 / & 0x200C0)
    uint32_t mnKeyFrameId;                 // +0x04  keyframe id (mask 0x20000: matches frameId>>17)
    AptActionBlock mActions;               // +0x08  the parsed action stream slot
};

// The sprite instance's registered-clip-event-handler list -- the placement's
// clipActions BLOCK view, the XB1 native-8 layout: {i32 count @0; pad;
// recArray ptr 8-aligned @+0x08}. (An earlier 4-packed view of this struct is
// retired; the GUIAPT64 drive set is uniformly XB1-form now -- apt8_repair.py
// normalizes every naturally-packed clipActions block -- so the faithful
// natural layout is restored, 2026-07-09.)
struct AptClipEventHandlerList
{
    int32_t             mnCount;       // +0x00
    AptClipEventHandler* mpHandlers;   // +0x08 (natural 8-aligned, XB1-form)
};

struct AptCharacterSpriteInstBase : public AptCharacterInst
{
    int32_t        mnGotoFrame;        // +0x20 x64 (-1 = none; console +0x10)
    // Console +0x14: one word of bit-fields. MSVC allocates bit-fields from the MSB on the
    // X360 (ARTIST HasClipAction 0x82AD50BC reads the mask with `srawi 8`; the ctor's
    // rlwimi at 0x82AFF85C writes 0xC0 into the top 28 bits) and from the LSB on x64
    // (`shl 8; sar 8`, ctor `(v & 0xF3000000) | 0x03000000`).
    int32_t        mnClipActions     : 24;  // AS clip-event-handler mask (signed)
    uint32_t       mbJustLoaded      : 1;
    uint32_t       mbIsPlaying       : 1;
    uint32_t       mnIsCustomControl : 2;
    // +0x18: the registered clip-event-handler list (null until handlers are set).
    // RECONCILED: this slot was modelled as `int32_t mnCurrentFrame`, but it is only
    // ever zero-initialised (never read as a frame) and AptDisplayList::_addToSetCaches
    // dereferences it as a pointer to the handler list -- so it is the handler-list
    // pointer, not a frame counter.
    AptClipEventHandlerList* mpClipEventHandlers;   // +0x28 x64 (console +0x18)
    AptDisplayList mDisplayList;       // +0x30 x64  child display list (8 bytes on x64)
    int32_t        mnLastActionFrame;  // +0x38 x64 (console +0x20)

    // Layout pinned against the x64 XB1 export (never called; member body gives
    // complete-class offsetof context).
    static void _AssertLayout()
    {
    }

    // @0x82AFF820 -- construct a sprite/movie-clip instance over pCharacter:
    // chain the AptCharacterInst base ctor, default-construct the child display
    // list, seed the frame/flags state, allocate the property hash into the
    // inherited mpProperties slot and wire its __proto__ to the registered sprite
    // class's prototype.
    explicit AptCharacterSpriteInstBase(AptCharacter* pCharacter);

    // @0x82AFF910 -- reset the vtable, destroy the embedded display list, then
    // chain to ~AptCharacterInst. Virtual like the base's (vtable 0x82145FD8 slot 0 is this class's
    // vector deleting destructor 0x82B00110, which frees through the global operator delete; the
    // leaves' own vtables 0x82145FE0 / 0x82145FE8 carry theirs). The destructor chains the embedded
    // mDisplayList + the AptCharacterInst base teardown.
    virtual ~AptCharacterSpriteInstBase();

    // @0x82AFE9E8 -- pre-teardown: forward to the embedded display list's
    // PreDestroy (release the placed children before the GC tears down). Vtable slot 1 of the sprite
    // family (0x82145FDC / FE4 hold 0x82AFE9E8; the animation leaf overrides it with 0x82AFE148 at
    // 0x82145FEC); the reference declares it virtual (AptCharacterInst.h:390).
    virtual void PreDestroy();

    // ---- packed clip-event handlers (the LOW 24 bits of mnClipActionFlags, x64) ----
    // @0x82AD50B8 -- true (nMask-masked) when any of the queried clip-event bits
    // are registered.
    APT_EXPORT int32_t HasClipAction(int32_t nMask) const;     // @0x82AD50B8
    // @0x82AD5080 -- register the nMask clip-event bits.
    APT_EXPORT AptCharacterSpriteInstBase* SetClipAction(int32_t nMask);      // @0x82AD5080
    // @0x82AD5098 -- clear the nMask clip-event bits.
    APT_EXPORT AptCharacterSpriteInstBase* RemoveClipAction(int32_t nMask);   // @0x82AD5098

    // @0x82AE4438 -- flag the owned render item as created dynamically (the
    // createEmptyMovieClip path): set/clear the render item's "created dynamic"
    // flag bit through the writable render item.
    void SetCreatedDynamic(bool bDynamic);          // @0x82AE4438
    // The reference's AptCharacterSpriteInstBase::GetCreatedDynamic (AptCharacterInst.cpp:482): the render item's
    // flag. ARTIST expands it in attachMovie (0x82B0D44C..0x82B0D4C8) and keeps the standalone copy 0x82AD5950.
    bool GetCreatedDynamic() const;
};
