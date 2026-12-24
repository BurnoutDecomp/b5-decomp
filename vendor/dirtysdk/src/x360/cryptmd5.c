// DirtySDK 5.5.3 cryptmd5.c (DecFIGS core/source/crypt/cryptmd5.c); ARTIST 0x82B408B8 (_CryptMD5Transform), 0x82B414B8,
// 0x82B414F8, 0x82B415C8. DirtySDK is C, so the unit is a C source.
#include "cryptmd5.h"
#include <string.h>

CGS_STATIC_ASSERT(sizeof(CryptMD5T) == 92, "ARTIST MD5 context extent");

// cryptmd5.c:107
static char* _MD5_HexChars = "0123456789abcdef";

#define MD5_ROTATE_LEFT(x, n) (((x) << (n)) | ((x) >> (32 - (n))))
#define MD5_F(x, y, z) (((y) ^ (z)) & (x) ^ (z))
#define MD5_G(x, y, z) (((x) ^ (y)) & (z) ^ (y))
#define MD5_H(x, y, z) ((x) ^ (y) ^ (z))
#define MD5_I(x, y, z) ((y) ^ ((x) | (~z)))
#define FF(a, b, c, d, x, s, ac) { (a) += MD5_F(b, c, d); (a) += (x); (a) += (u32)(ac); (a) = MD5_ROTATE_LEFT(a, s); (a) += (b); }
#define GG(a, b, c, d, x, s, ac) { (a) += MD5_G(b, c, d); (a) += (x); (a) += (u32)(ac); (a) = MD5_ROTATE_LEFT(a, s); (a) += (b); }
#define HH(a, b, c, d, x, s, ac) { (a) += MD5_H(b, c, d); (a) += (x); (a) += (u32)(ac); (a) = MD5_ROTATE_LEFT(a, s); (a) += (b); }
#define II(a, b, c, d, x, s, ac) { (a) += MD5_I(b, c, d); (a) += (x); (a) += (u32)(ac); (a) = MD5_ROTATE_LEFT(a, s); (a) += (b); }

// ARTIST 0x82B408B8, cryptmd5.c:135. The 64 steps are the unrolled RFC 1321 rounds; every step reads its word through
// DWARF's volatile pVector (one lwz per use, in step order). The word loop (0x82B408C8..0x82B40910) decrements the
// block pointer once per byte, sequenced through DWARF's local a: one expression with four *--pBlock is unsequenced and
// the XDK folds the four loads into a multiply.
// Remaining difference (nonmatching 72.7): ARTIST adds x + (F + a) where ours adds (F + a) + x, and the eight F/G
// operand pairs (xor) come out in the opposite order; no macro spelling changes either (D18: nothing evidenced found).
static void _CryptMD5Transform(CryptMD5T* pContext, const u8* pBlock)
{
    u32 a;
    u32 b;
    u32 c;
    u32 d;
    u32 uData[16];
    // DWARF cryptmd5.c:143 declares pVector as uint32_t volatile*
    u32 volatile* pVector;

    pBlock += 64;
    pVector = uData + 16;
    do
    {
        pVector--;
        a = *--pBlock;
        a = (a << 8) + *--pBlock;
        a = (a << 8) + *--pBlock;
        a = (a << 8) + *--pBlock;
        *pVector = a;
    } while (pVector != uData);

    a = pContext->uRegs[0];
    b = pContext->uRegs[1];
    c = pContext->uRegs[2];
    d = pContext->uRegs[3];

    FF(a, b, c, d, pVector[0], 7, 0xd76aa478);
    FF(d, a, b, c, pVector[1], 12, 0xe8c7b756);
    FF(c, d, a, b, pVector[2], 17, 0x242070db);
    FF(b, c, d, a, pVector[3], 22, 0xc1bdceee);
    FF(a, b, c, d, pVector[4], 7, 0xf57c0faf);
    FF(d, a, b, c, pVector[5], 12, 0x4787c62a);
    FF(c, d, a, b, pVector[6], 17, 0xa8304613);
    FF(b, c, d, a, pVector[7], 22, 0xfd469501);
    FF(a, b, c, d, pVector[8], 7, 0x698098d8);
    FF(d, a, b, c, pVector[9], 12, 0x8b44f7af);
    FF(c, d, a, b, pVector[10], 17, 0xffff5bb1);
    FF(b, c, d, a, pVector[11], 22, 0x895cd7be);
    FF(a, b, c, d, pVector[12], 7, 0x6b901122);
    FF(d, a, b, c, pVector[13], 12, 0xfd987193);
    FF(c, d, a, b, pVector[14], 17, 0xa679438e);
    FF(b, c, d, a, pVector[15], 22, 0x49b40821);
    GG(a, b, c, d, pVector[1], 5, 0xf61e2562);
    GG(d, a, b, c, pVector[6], 9, 0xc040b340);
    GG(c, d, a, b, pVector[11], 14, 0x265e5a51);
    GG(b, c, d, a, pVector[0], 20, 0xe9b6c7aa);
    GG(a, b, c, d, pVector[5], 5, 0xd62f105d);
    GG(d, a, b, c, pVector[10], 9, 0x02441453);
    GG(c, d, a, b, pVector[15], 14, 0xd8a1e681);
    GG(b, c, d, a, pVector[4], 20, 0xe7d3fbc8);
    GG(a, b, c, d, pVector[9], 5, 0x21e1cde6);
    GG(d, a, b, c, pVector[14], 9, 0xc33707d6);
    GG(c, d, a, b, pVector[3], 14, 0xf4d50d87);
    GG(b, c, d, a, pVector[8], 20, 0x455a14ed);
    GG(a, b, c, d, pVector[13], 5, 0xa9e3e905);
    GG(d, a, b, c, pVector[2], 9, 0xfcefa3f8);
    GG(c, d, a, b, pVector[7], 14, 0x676f02d9);
    GG(b, c, d, a, pVector[12], 20, 0x8d2a4c8a);
    HH(a, b, c, d, pVector[5], 4, 0xfffa3942);
    HH(d, a, b, c, pVector[8], 11, 0x8771f681);
    HH(c, d, a, b, pVector[11], 16, 0x6d9d6122);
    HH(b, c, d, a, pVector[14], 23, 0xfde5380c);
    HH(a, b, c, d, pVector[1], 4, 0xa4beea44);
    HH(d, a, b, c, pVector[4], 11, 0x4bdecfa9);
    HH(c, d, a, b, pVector[7], 16, 0xf6bb4b60);
    HH(b, c, d, a, pVector[10], 23, 0xbebfbc70);
    HH(a, b, c, d, pVector[13], 4, 0x289b7ec6);
    HH(d, a, b, c, pVector[0], 11, 0xeaa127fa);
    HH(c, d, a, b, pVector[3], 16, 0xd4ef3085);
    HH(b, c, d, a, pVector[6], 23, 0x04881d05);
    HH(a, b, c, d, pVector[9], 4, 0xd9d4d039);
    HH(d, a, b, c, pVector[12], 11, 0xe6db99e5);
    HH(c, d, a, b, pVector[15], 16, 0x1fa27cf8);
    HH(b, c, d, a, pVector[2], 23, 0xc4ac5665);
    II(a, b, c, d, pVector[0], 6, 0xf4292244);
    II(d, a, b, c, pVector[7], 10, 0x432aff97);
    II(c, d, a, b, pVector[14], 15, 0xab9423a7);
    II(b, c, d, a, pVector[5], 21, 0xfc93a039);
    II(a, b, c, d, pVector[12], 6, 0x655b59c3);
    II(d, a, b, c, pVector[3], 10, 0x8f0ccc92);
    II(c, d, a, b, pVector[10], 15, 0xffeff47d);
    II(b, c, d, a, pVector[1], 21, 0x85845dd1);
    II(a, b, c, d, pVector[8], 6, 0x6fa87e4f);
    II(d, a, b, c, pVector[15], 10, 0xfe2ce6e0);
    II(c, d, a, b, pVector[6], 15, 0xa3014314);
    II(b, c, d, a, pVector[13], 21, 0x4e0811a1);
    II(a, b, c, d, pVector[4], 6, 0xf7537e82);
    II(d, a, b, c, pVector[11], 10, 0xbd3af235);
    II(c, d, a, b, pVector[2], 15, 0x2ad7d2bb);
    II(b, c, d, a, pVector[9], 21, 0xeb86d391);
    pContext->uRegs[0] += a;
    pContext->uRegs[1] += b;
    pContext->uRegs[2] += c;
    pContext->uRegs[3] += d;
}

// ARTIST 0x82B414B8 (CryptMD5Init)
void CryptMD5Init(CryptMD5T* pContext)
{
    pContext->uCount = 0;
    pContext->uRegs[0] = 0x67452301;
    pContext->uRegs[1] = 0xefcdab89;
    pContext->uRegs[2] = 0x98badcfe;
    pContext->uRegs[3] = 0x10325476;
}

// ARTIST 0x82B414F8 (cryptmd5.c:305; the locals are DWARF's, the statement order is the PS3 -O0 body's, 0xF0D2F0)
void CryptMD5Update(CryptMD5T* pContext, const void* _pBuffer, s32 iLength)
{
    s32 uAdd;
    u32 uCount;
    const u8* pBuffer;

    pBuffer = (const u8*)_pBuffer;
    if (iLength < 0)
    {
        for (iLength = 0; pBuffer[iLength] != 0; iLength++)
            ;
    }
    uCount = pContext->uCount & 63;
    pContext->uCount += iLength;
    if (uCount != 0)
    {
        uAdd = 64 - uCount;
        if (iLength < uAdd)
        {
            memcpy(pContext->strData + uCount, pBuffer, iLength);
            return;
        }
        memcpy(pContext->strData + uCount, pBuffer, uAdd);
        pBuffer += uAdd;
        iLength -= uAdd;
        _CryptMD5Transform(pContext, pContext->strData);
    }
    while (iLength >= 64)
    {
        _CryptMD5Transform(pContext, pBuffer);
        pBuffer += 64;
        iLength -= 64;
    }
    if (iLength > 0)
        memcpy(pContext->strData, pBuffer, iLength);
}

// ARTIST 0x82B415C8 (cryptmd5.c:378); ARTIST loads the hex table's address from .data (0x82F858B0), a non-const pointer
// variable in DWARF (cryptmd5.c:107)
void CryptMD5Final(CryptMD5T* pContext, void* _pBuffer, s32 iLength)
{
    s32 uIndex;
    u32 uZero;
    u32* pZero;
    u32 uData;
    u8* pBuffer;

    pBuffer = (u8*)_pBuffer;
    uZero = 0;
    uData = 0;
    uIndex = pContext->uCount & 63;
    pContext->strData[uIndex++] = 0x80;
    if (uIndex > 56)
    {
        pContext->strData[uIndex] = 0;
        pContext->strData[uIndex + 1] = 0;
        pContext->strData[uIndex + 2] = 0;
        pContext->strData[uIndex + 3] = 0;
        pContext->strData[uIndex + 4] = 0;
        pContext->strData[uIndex + 5] = 0;
        pContext->strData[uIndex + 6] = 0;
        pContext->strData[uIndex + 7] = 0;
        _CryptMD5Transform(pContext, pContext->strData);
        uIndex = 0;
    }
    pContext->strData[uIndex] = 0;
    pContext->strData[uIndex + 1] = 0;
    pContext->strData[uIndex + 2] = 0;
    // ARTIST 0x82B41650: the word-zeroing loop has no entry guard (a do-while); its counter is uZero
    uZero = (uIndex + 3) >> 2;
    pZero = (u32*)pContext->strData + uZero;
    do
    {
        *pZero++ = 0;
        uZero++;
    } while (uZero < 16);
    pContext->strData[56] = (u8)(pContext->uCount << 3);
    pContext->strData[57] = (u8)(pContext->uCount >> 5);
    pContext->strData[58] = (u8)(pContext->uCount >> 13);
    pContext->strData[59] = (u8)(pContext->uCount >> 21);
    pContext->strData[60] = (u8)(pContext->uCount >> 29);
    _CryptMD5Transform(pContext, pContext->strData);

    for (uIndex = 0; uIndex < 16; uIndex++)
    {
        if ((uIndex & 3) == 0)
            uData = pContext->uRegs[uIndex >> 2];
        if (iLength >= 33)
        {
            *pBuffer++ = _MD5_HexChars[(uData >> 4) & 15];
            *pBuffer++ = _MD5_HexChars[uData & 15];
        }
        else if (uIndex < iLength)
        {
            *pBuffer++ = (u8)uData;
        }
        uData >>= 8;
    }
    if (iLength >= 33)
        *pBuffer = 0;
}
