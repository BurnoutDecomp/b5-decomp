#pragma once

#include "types.hpp"
#include <cstddef>   // size_t

// AttribSys generic allocation hooks (AttribSys v1.2.1.2). The vendor library routes
// every raw allocation/deallocation through these two hooks, which forward onto the
// engine's static AttribSys package allocator and keep the hash-map byte census.
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Alloc @ 0x821F0478
//   Attrib::Free  @ 0x82804270
//
// `Attrib` is a vendor (AttribSys) library boundary, so its identifiers are preserved
// per the naming convention.
namespace Attrib
{
    void AllocationAccounting(size_t lnBytes, bool lbAdd);

    // ARTIST 0x821F0478 accounts for the bytes and requests them with default allocator flags.
    void* Alloc(size_t lnSize, const char* lpcTag = 0);

    // @ 0x82804270 -- the AttribSys library's generic deallocation hook. Decrement the
    // shared live-byte census by lnSize, refresh the high-water mark, then (only when
    // both block and size are non-zero) hand the block back to the AttribSys package
    // allocator. Delegates to HashMapTablePolicy::FreeWithCensusIf so the census statics
    // are defined exactly once.
    void* Free(void* lpBlock, size_t lnSize, const char* lpcTag);
}
