#pragma once

// prefetch (DecFIGS eauk_common/Common/PS3/EAUtils.h:22 `extern void prefetch(const void* data)`; the X360 directory is not in DWARF, so
// this path is provisional). ARTIST keeps one unoptimised copy, 0x82908220 (`dcbt` with its operands homed on the stack: an inline
// assembly body); here it is the XDK intrinsic.
#include <ppcintrinsics.h>

inline void prefetch(const void* data)
{
    __dcbt(0, data);
}
