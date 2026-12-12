#pragma once

// ============================================================================
// SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionCommon.h
//
// DecFIGS DWARF LionCommon.h:27 -- LionRelocate<T, TParent>(T* pVal, TParent* pParent), the
// header-inline template every Lion record's Relocate runs once per serialised link; its one
// local is `uint32_t luOffset` (LionCommon.h:29). A saved record holds each link as a byte
// offset from the record that owns it (Delocate writes `link - owner`); Relocate turns it back
// into an address. The null test belongs to the caller: the PS3 body of Relocate guards each
// call (`if (mpX) mpX = LionRelocate(mpX, this)`, 0xD1FFAC..0xD20050) and the template itself
// is the single `add` of 0xD4DDEC (`pParent + pVal`). DWARF names 17 instantiations (the Lion
// descriptor / behaviour / wave-form / material / effect chain and the Groper UI records) and
// the universe holds no out-of-line copy: ARTIST expands it at every caller.
// ============================================================================

#include "types.hpp"

template <class T, class TParent>
T* LionRelocate(T* pVal, TParent* pParent)
{
    // DWARF LionCommon.h:29 luOffset; PS3 0xD4DDEC adds the parent's address to it.
    u32 luOffset = reinterpret_cast<u32>(pVal);
    // DWARF LionCommon.h:27: the result is the parent address plus the saved offset (32-bit link slot).
    return reinterpret_cast<T*>(reinterpret_cast<u32>(pParent) + luOffset);
}
