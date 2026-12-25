#pragma once

#include <cstddef>

#include <xtl.h>   // XMemAlloc / XMemFree

// The Windows Media video encoder replaces the global allocation operators with inline calls to the XDK heap.
// ARTIST shows the compiler's own code for new[] and delete[] around XMemAlloc and XMemFree: the element-count
// cookie and the overflow checks of new CVideoFrameAnalyst[n] (0x82A492C0..0x82A4930C), the 0x3FFFFFFF check of a
// 4-byte array (0x82A49378, 0x82A7E924, 0x82AC1A1C) and the 0x7FFFFFFF check of a 2-byte one (0x82AC168C), and
// CVideoFrameAnalyst's vector deleting destructor frees through XMemFree (0x82A490C8). Every call carries the
// attributes 0x248C8000. No build names the header that declared them.
static const DWORD KU_WMV_XMEM_ATTRIBUTES = 0x248C8000u;

// Inline: ARTIST has no copy of its own. The two deletes pass a null pointer on: the vector deleting destructor frees
// without a test of its own (0x82A49188, 0x82A491B4).
inline void* __cdecl operator new(size_t luSize)
{
    return XMemAlloc(luSize, KU_WMV_XMEM_ATTRIBUTES);
}

inline void* __cdecl operator new[](size_t luSize)
{
    return XMemAlloc(luSize, KU_WMV_XMEM_ATTRIBUTES);
}

inline void __cdecl operator delete(void* lpMemory)
{
    XMemFree(lpMemory, KU_WMV_XMEM_ATTRIBUTES);
}

inline void __cdecl operator delete[](void* lpMemory)
{
    XMemFree(lpMemory, KU_WMV_XMEM_ATTRIBUTES);
}
