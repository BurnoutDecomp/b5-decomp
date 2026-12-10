// DirtySDK platform -- string helpers (platform/plat-str.c, DWARF plat-str.c:63..:390). DirtySDK is C: this unit
// replaces plat-str.cpp and the hand-written x360/strnzcpy_x360.cpp, and keeps DWARF's function order and locals.
// ARTIST lays these out at 0x82B2AA68..0x82B2ADD8.

#include "platform.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

// The runtime's _vsnprintf has the semantics the SDK was written against: -1 when the
// output is truncated, no terminator when it fills the count exactly. A result that
// does not fit is reported (and terminated) as an empty string.
s32 ds_vsnzprintf(char* pBuffer, s32 iLength, const char* pFormat, va_list Args)
{
    s32 iResult;

    if (--iLength < 0)
    {
        return 0;
    }
    iResult = _vsnprintf(pBuffer, iLength, pFormat, Args);
    if ((iResult > iLength) || (iResult < 0))
    {
        iResult = 0;
    }
    pBuffer[iResult] = 0;
    return iResult;
}

s32 ds_snzprintf(char* pBuffer, s32 iLength, const char* pFormat, ...)
{
    s32 iResult;
    va_list args;

    if (--iLength < 0)
    {
        return 0;
    }
    va_start(args, pFormat);
    iResult = _vsnprintf(pBuffer, iLength, pFormat, args);
    va_end(args);
    if ((iResult > iLength) || (iResult < 0))
    {
        iResult = 0;
    }
    pBuffer[iResult] = 0;
    return iResult;
}

// DWARF plat-str.c:156 (locals iFirst, iIndex, pMatch). A match is returned by pointing the walk at the empty string.
char* ds_stristr(const char* pHaystack, const char* pNeedle)
{
    s32 iFirst;
    s32 iIndex;
    char* pMatch;

    pMatch = 0;
    if (pHaystack && *pHaystack && pNeedle && *pNeedle)
    {
        iFirst = tolower((unsigned char)*pNeedle);
        while (*pHaystack)
        {
            if (tolower((unsigned char)*pHaystack) == iFirst)
            {
                for (iIndex = 1;; ++iIndex)
                {
                    if (!pNeedle[iIndex])
                    {
                        pMatch = (char*)pHaystack;
                        pHaystack = "";
                        break;
                    }
                    if (!pHaystack[iIndex])
                        break;
                    if (tolower((unsigned char)pHaystack[iIndex]) != tolower((unsigned char)pNeedle[iIndex]))
                        break;
                }
            }
            ++pHaystack;
        }
    }
    return pMatch;
}

// DWARF plat-str.c:208.
s32 ds_stricmp(const char* pString1, const char* pString2)
{
    s32 r;
    char c1;
    char c2;

    do
    {
        c1 = *pString1++;
        if (c1 >= 'A' && c1 <= 'Z')
            c1 ^= 0x20;
        c2 = *pString2++;
        if (c2 >= 'A' && c2 <= 'Z')
            c2 ^= 0x20;
        r = c1 - c2;
    } while (c1 && !r);
    return r;
}

// DWARF plat-str.c:240.
s32 ds_strnicmp(const char* pString1, const char* pString2, u32 uCount)
{
    s32 r;
    char c1;
    char c2;
    u32 uPos;

    if (!uCount)
        return 0;
    uPos = 0;
    do
    {
        c1 = *pString1++;
        if (c1 >= 'A' && c1 <= 'Z')
            c1 ^= 0x20;
        c2 = *pString2++;
        if (c2 >= 'A' && c2 <= 'Z')
            c2 ^= 0x20;
        r = c1 - c2;
        ++uPos;
    } while (c1 && !r && uPos < uCount);
    return r;
}

// DWARF plat-str.c:278.
char* ds_strnzcpy(char* pDest, const char* pSource, s32 iCount)
{
    strncpy(pDest, pSource, iCount);
    pDest[iCount - 1] = 0;
    return pDest;
}

// DWARF plat-str.c:304 (local iIndex).
s32 ds_strsubzcpy(char* pDst, s32 iDstLen, const char* pSrc, s32 iSrcLen)
{
    s32 iIndex;

    if (--iDstLen < 0)
        return 0;
    for (iIndex = 0; iIndex < iSrcLen && iIndex < iDstLen && pSrc[iIndex]; ++iIndex)
        pDst[iIndex] = pSrc[iIndex];
    pDst[iIndex] = 0;
    return iIndex;
}

// DWARF plat-str.c:344 (locals iDst, iSrc).
s32 ds_strnzcat(char* pDst, const char* pSrc, s32 iDstLen)
{
    s32 iDst;
    s32 iSrc;

    if (--iDstLen < 0)
        return 0;
    for (iDst = 0; iDst < iDstLen && pDst[iDst]; ++iDst)
        ;
    for (iSrc = 0; iDst < iDstLen && pSrc[iSrc]; ++iSrc)
        pDst[iDst++] = pSrc[iSrc];
    pDst[iDst] = 0;
    return iDst;
}

// DWARF plat-str.c:390 (locals iDst, iSrc).
s32 ds_strsubzcat(char* pDst, s32 iDstLen, const char* pSrc, s32 iSrcLen)
{
    s32 iDst;
    s32 iSrc;

    if (--iDstLen < 0)
        return 0;
    for (iDst = 0; iDst < iDstLen && pDst[iDst]; ++iDst)
        ;
    for (iSrc = 0; iDst < iDstLen && iSrc < iSrcLen && pSrc[iSrc]; ++iSrc)
        pDst[iDst++] = pSrc[iSrc];
    pDst[iDst] = 0;
    return iDst;
}
