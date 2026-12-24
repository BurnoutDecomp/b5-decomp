#include "types.hpp"

// ARTIST 0x82B302C8. Emits one UCS-2 code point without a terminator.
// DWARF lobbyutf8.c:166 (iCodeSize :167). The lead and trail marks are char constants, sign-extended in ARTIST (0x82B302F0, 0x82B3030C, 0x82B30330).
extern "C" s32 Utf8EncodeFromUCS2CodePt(char* pOutPtr, u16 uCodePt)
{
    s32 iCodeSize;
    if (uCodePt < 0x80)
    {
        pOutPtr[0] = (char)uCodePt;
        iCodeSize = 1;
    }
    else if (uCodePt < 0x800)
    {
        pOutPtr[0] = '\xC0' | (uCodePt >> 6);
        pOutPtr[1] = '\x80' | (uCodePt & 0x3f);
        iCodeSize = 2;
    }
    else
    {
        pOutPtr[0] = '\xE0' | (uCodePt >> 12);
        pOutPtr[1] = '\x80' | ((uCodePt >> 6) & 0x3f);
        pOutPtr[2] = '\x80' | (uCodePt & 0x3f);
        iCodeSize = 3;
    }
    return iCodeSize;
}

// ARTIST 0x82B30340. The return count includes the terminating byte.
extern "C" s32 Utf8EncodeFromUCS2(char* pOutStr, s32 iBufLen, const u16* pInStr)
{
    const s32 iLimit = iBufLen - 2;
    s32 iStrLen = 0;
    while (*pInStr && iStrLen < iLimit)
    {
        iStrLen += Utf8EncodeFromUCS2CodePt(pOutStr + iStrLen, *pInStr);
        ++pInStr;
    }
    pOutStr[iStrLen] = 0;
    return iStrLen + 1;
}
