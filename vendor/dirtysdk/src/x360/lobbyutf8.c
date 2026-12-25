#include "types.hpp"

// DWARF lobbyutf8.c:120; expanded in Utf8DecodeToUCS2 (0x82B303C8..0x82B30444). A four-byte code has no UCS-2 form.
static s32 _Utf8DecodeToUCS2(u16* pOutPtr, const unsigned char* pStr)
{
    s32 iCodeSize;
    if ((*pStr & 0x80) == 0)
    {
        *pOutPtr = *pStr;
        iCodeSize = 1;
    }
    else if ((*pStr & 0xe0) == 0xc0)
    {
        *pOutPtr = ((*pStr & ~0xe0) << 6) | (pStr[1] & ~0xc0);
        iCodeSize = 2;
    }
    else if ((*pStr & 0xf0) == 0xe0)
    {
        *pOutPtr = ((*pStr & ~0xf0) << 12) | ((pStr[1] & ~0xc0) << 6) | (pStr[2] & ~0xc0);
        iCodeSize = 3;
    }
    else
    {
        iCodeSize = 4;
    }
    return iCodeSize;
}

// ARTIST 0x82B302C8. Emits one UCS-2 code point without a terminator.
// DWARF lobbyutf8.c:166 (iCodeSize :167). The lead and trail marks are char constants, sign-extended in ARTIST (0x82B302F0, 0x82B3030C, 0x82B30330).
s32 Utf8EncodeFromUCS2CodePt(char* pOutPtr, u16 uCodePt)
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
s32 Utf8EncodeFromUCS2(char* pOutStr, s32 iBufLen, const u16* pInStr)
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

// ARTIST 0x82B30398; DWARF lobbyutf8.c:431. The return count includes the terminator.
s32 Utf8DecodeToUCS2(u16* pOutStr, s32 iBufLen, const char* pInStr)
{
    s32 iSrcIdx;
    s32 iStrLen;
    s32 iCodeSize;
    iBufLen -= 1;
    for (iStrLen = 0, iSrcIdx = 0; (pInStr[iSrcIdx] != 0) && (iStrLen < iBufLen); iSrcIdx += iCodeSize)
    {
        iCodeSize = _Utf8DecodeToUCS2(&pOutStr[iStrLen], (const unsigned char*)&pInStr[iSrcIdx]);
        if (iCodeSize <= 3)
        {
            iStrLen += 1;
        }
    }
    pOutStr[iStrLen] = 0;
    return iStrLen + 1;
}
