// DirtySDK lobbycheat.c, ARTIST 82B34700; checks only configured native ranges.
#include "types.hpp"
#include "dirtylib.h"
#include "cryptmd5.h"
static s32 _Cheat_uMinRange = 0x00100000;
static s32 _Cheat_uMaxRange = 0x02000000;
// DWARF lobbycheat.c:67 (cDigit :68, uValue :69).
static const char* _CheatParseHex(const char* pStrRange, s32* puValue)
{
    char cDigit;
    s32 uValue = 0;
    while (((*pStrRange >= '0') && (*pStrRange <= '9')) || ((*pStrRange >= 'a') && (*pStrRange <= 'f')) || ((*pStrRange >= 'A') && (*pStrRange <= 'F')))
    {
        cDigit = *pStrRange;
        if (cDigit > '9') cDigit += 9;
        uValue = (uValue << 4) | (cDigit & 15);
        ++pStrRange;
    }
    *puValue = uValue;
    return pStrRange;
}
// DWARF lobbycheat.c:119.
static const char* _CheatParseRange(const char* pStrRange, s32* puRangeStart, s32* puRangeEnd)
{
    pStrRange = _CheatParseHex(pStrRange, puRangeStart);
    if (*pStrRange != ':') return 0;
    pStrRange = _CheatParseHex(pStrRange + 1, puRangeEnd);
    if (*pStrRange == ',') ++pStrRange;
    return pStrRange;
}
// DWARF lobbycheat.c:164 (CryptContext :165, uRangeStart / uRangeEnd :166, pStartRange :167).
void CheatCalcResponse(const char* pStrRange, u32 uStrSize, unsigned char* pOutput, u32 uOutputSize)
{
    CryptMD5T CryptContext;
    // ARTIST 82B34744 loads the end value without initialization; a malformed
    // range without ':' can reach the same indeterminate comparison.
    s32 uRangeStart, uRangeEnd;
    const char* pStartRange = pStrRange;
    CryptMD5Init(&CryptContext);
    CryptMD5Update(&CryptContext, pStrRange, (s32)(uStrSize));
    while (pStrRange != 0)
    {
        pStrRange = _CheatParseRange(pStrRange, &uRangeStart, &uRangeEnd);
        if (uRangeStart == 0 || uRangeEnd == 0) break;
        NetPrintfCode("CheatCalcResponse: Range to check: [%08X:%08X]\n", uRangeStart, uRangeEnd);
        if (uRangeStart >= _Cheat_uMinRange && uRangeEnd < _Cheat_uMaxRange && uRangeStart < uRangeEnd)
            CryptMD5Update(&CryptContext, (const void*)(uRangeStart), uRangeEnd - uRangeStart);
        else
            NetPrintfCode("CheatCalcReponse: WARNING, invalid range [0x%08x, 0x%08x) rejected.\n", uRangeStart, uRangeEnd);
    }
    CryptMD5Update(&CryptContext, pStartRange, (s32)(uStrSize));
    CryptMD5Final(&CryptContext, pOutput, (s32)(uOutputSize));
}
