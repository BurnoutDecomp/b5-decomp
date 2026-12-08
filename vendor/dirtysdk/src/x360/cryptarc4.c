// DirtySDK 5.5.3 cryptarc4.c (DecFIGS core/source/crypt/cryptarc4.c); ARTIST 0x82B3B200, 0x82B3B298, 0x82B3B300.
// DirtySDK is C, so the unit is a C source; the locals are DWARF's (:86..:89, :148..:151, :193..:196).
#include "cryptarc4.h"
#include <stddef.h>

CGS_STATIC_ASSERT(sizeof(CryptArc4T) == 0x102, "ARTIST ARC4 state extent");
CGS_STATIC_ASSERT(offsetof(CryptArc4T, walk) == 0x100, "ARTIST ARC4 walk index");
CGS_STATIC_ASSERT(offsetof(CryptArc4T, swap) == 0x101, "ARTIST ARC4 swap index");

// ARTIST 0x82B3B200
void CryptArc4Init(CryptArc4T* pState, const u8* pKeyBuf, s32 iKeyLen, s32 iIter)
{
    u32 uWalk;
    u8 uSwap;
    u8 uTemp0;
    u8 uTemp1;

    if (iIter < 1)
        iIter = 1;
    pState->walk = 0;
    pState->swap = 0;
    for (uWalk = 0; uWalk < 256; uWalk++)
        pState->state[uWalk] = (u8)uWalk;

    if (iKeyLen > 0)
    {
        for (uSwap = 0; iIter > 0; iIter--)
        {
            for (uWalk = 0; uWalk < 256; uWalk++)
            {
                uTemp0 = pState->state[uWalk];
                uSwap = (u8)(uSwap + uTemp0 + pKeyBuf[uWalk % iKeyLen]);
                uTemp1 = pState->state[uSwap];
                pState->state[uWalk] = uTemp1;
                pState->state[uSwap] = uTemp0;
            }
        }
    }
}

// ARTIST 0x82B3B298
void CryptArc4Apply(CryptArc4T* pState, u8* pBuffer, s32 iLength)
{
    u32 uTemp0;
    u32 uTemp1;
    u32 uWalk;
    u32 uSwap;

    uWalk = pState->walk;
    uSwap = pState->swap;
    for (; iLength > 0; iLength--, pBuffer++)
    {
        uWalk = (uWalk + 1) & 0xFF;
        uTemp0 = pState->state[uWalk];
        uSwap = (uSwap + uTemp0) & 0xFF;
        uTemp1 = pState->state[uSwap];
        pState->state[uWalk] = (u8)uTemp1;
        pState->state[uSwap] = (u8)uTemp0;
        *pBuffer ^= pState->state[(uTemp0 + uTemp1) & 0xFF];
    }
    pState->walk = (u8)uWalk;
    pState->swap = (u8)uSwap;
}

// ARTIST 0x82B3B300
void CryptArc4Advance(CryptArc4T* pState, s32 iLength)
{
    u32 uTemp0;
    u32 uTemp1;
    u32 uWalk;
    u32 uSwap;

    uWalk = pState->walk;
    uSwap = pState->swap;
    for (; iLength > 0; iLength--)
    {
        uWalk = (uWalk + 1) & 0xFF;
        uTemp0 = pState->state[uWalk];
        uSwap = (uSwap + uTemp0) & 0xFF;
        uTemp1 = pState->state[uSwap];
        pState->state[uWalk] = (u8)uTemp1;
        pState->state[uSwap] = (u8)uTemp0;
    }
    pState->walk = (u8)uWalk;
    pState->swap = (u8)uSwap;
}
