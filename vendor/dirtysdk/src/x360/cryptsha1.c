// DirtySDK 5.5.3 cryptsha1.c (DecFIGS core/source/crypt/cryptsha1.c); ARTIST 0x82B41720 (_CryptSha1ProcessBlock),
// 0x82B41980, 0x82B419D0, 0x82B41AC8. DirtySDK is C, so the unit is a C source; the locals are DWARF's
// (_CryptSha1CopyHash :72..:74, _CryptSha1ProcessBlock :124..:169, Update :231/:232, Final :289..:291).
#include "cryptsha1.h"
#include <stddef.h>
#include <string.h>

CGS_STATIC_ASSERT(sizeof(CryptSha1T) == 0x5C, "ARTIST SHA-1 state extent");
CGS_STATIC_ASSERT(offsetof(CryptSha1T, strData) == 0x1C, "ARTIST SHA-1 input block");

#define SHA1_ROTL(bits, word) (((word) << (bits)) | ((word) >> (32 - (bits))))

// cryptsha1.c:72. Remaining difference of CryptSha1Final (nonmatching 96.6): the copy loop ends with bne in ARTIST (0x82B41C1C),
// blt here; the clamp-then-for form, a ternary clamp and a combined i < uLength && i < 20 test all give blt or a worse score.
static void _CryptSha1CopyHash(CryptSha1T* pSha1, void* pBuffer, u32 uLength)
{
    u8* pOutput;
    u32 i;

    pOutput = (u8*)pBuffer;
    uLength = (uLength > 20) ? 20 : uLength;
    for (i = 0; i < uLength; i++)
        pOutput[i] = (u8)(pSha1->H[i >> 2] >> ((3 - (i & 3)) * 8));
}

// ARTIST 0x82B41720, cryptsha1.c:124
static void _CryptSha1ProcessBlock(CryptSha1T* pSha1, const u8* M)
{
    u32 i;
    u32 t;
    u32 A;
    u32 B;
    u32 C;
    u32 D;
    u32 E;
    u32 W[80];

    for (t = 0; t < 16; t++)
        W[t] = ((u32)M[t * 4] << 24) | ((u32)M[t * 4 + 1] << 16) | ((u32)M[t * 4 + 2] << 8) | (u32)M[t * 4 + 3];
    for (t = 16; t < 80; t++)
        W[t] = SHA1_ROTL(1, W[t - 3] ^ W[t - 8] ^ W[t - 14] ^ W[t - 16]);

    A = pSha1->H[0];
    B = pSha1->H[1];
    C = pSha1->H[2];
    D = pSha1->H[3];
    E = pSha1->H[4];

    for (t = 0; t < 20; t++)
    {
        u32 TEMP = SHA1_ROTL(5, A) + ((B & C) | ((~B) & D)) + W[t] + E + 0x5A827999u;
        E = D;
        D = C;
        C = SHA1_ROTL(30, B);
        B = A;
        A = TEMP;
    }
    for (t = 20; t < 40; t++)
    {
        u32 TEMP = SHA1_ROTL(5, A) + (B ^ C ^ D) + E + W[t] + 0x6ED9EBA1u;
        E = D;
        D = C;
        C = SHA1_ROTL(30, B);
        B = A;
        A = TEMP;
    }
    for (; t < 60; t++)
    {
        u32 TEMP = SHA1_ROTL(5, A) + ((B & C) | ((B | C) & D)) + E + W[t] + 0x8F1BBCDCu;
        E = D;
        D = C;
        C = SHA1_ROTL(30, B);
        B = A;
        A = TEMP;
    }
    for (t = 60; t < 80; t++)
    {
        u32 TEMP = SHA1_ROTL(5, A) + (B ^ C ^ D) + W[t] + E + 0xCA62C1D6u;
        E = D;
        D = C;
        C = SHA1_ROTL(30, B);
        B = A;
        A = TEMP;
    }

    pSha1->H[0] += A;
    pSha1->H[1] += B;
    pSha1->H[2] += C;
    pSha1->H[3] += D;
    pSha1->H[4] += E;
}

// ARTIST 0x82B41980
void CryptSha1Init(CryptSha1T* pSha1)
{
    pSha1->uCount = 0;
    pSha1->uPartialCount = 0;
    pSha1->H[0] = 0x67452301u;
    pSha1->H[1] = 0xEFCDAB89u;
    pSha1->H[2] = 0x98BADCFEu;
    pSha1->H[3] = 0x10325476u;
    pSha1->H[4] = 0xC3D2E1F0u;
}

// ARTIST 0x82B419D0
void CryptSha1Update(CryptSha1T* pSha1, const u8* pInput, u32 uInputLen)
{
    if (pSha1->uPartialCount != 0)
    {
        u32 uWant = 64 - pSha1->uPartialCount;
        u32 uHave = (uWant > uInputLen) ? uInputLen : uWant;

        memcpy(pSha1->strData + pSha1->uPartialCount, pInput, uHave);
        pInput += uHave;
        uInputLen -= uHave;

        if (uHave == uWant)
        {
            _CryptSha1ProcessBlock(pSha1, pSha1->strData);
            pSha1->uCount += 64;
            pSha1->uPartialCount = 0;
        }
        else
        {
            pSha1->uPartialCount += uHave;
        }
    }

    for (; uInputLen >= 64; uInputLen -= 64, pInput += 64)
    {
        _CryptSha1ProcessBlock(pSha1, pInput);
        pSha1->uCount += 64;
    }

    if (uInputLen != 0)
    {
        memcpy(pSha1->strData + pSha1->uPartialCount, pInput, uInputLen);
        pSha1->uPartialCount += uInputLen;
    }
}

// ARTIST 0x82B41AC8
void CryptSha1Final(CryptSha1T* pSha1, void* pBuffer, u32 uLength)
{
    u32 i;
    u8 uPad = 0x80;
    u32 uSpace;

    pSha1->uCount += pSha1->uPartialCount;
    uSpace = 64 - pSha1->uPartialCount;
    if (uSpace < 9)
    {
        pSha1->strData[pSha1->uPartialCount] = uPad;
        for (i = pSha1->uPartialCount + 1; i < 64; i++)
            pSha1->strData[i] = 0;
        _CryptSha1ProcessBlock(pSha1, pSha1->strData);
        pSha1->uPartialCount = 0;
        uPad = 0;
    }

    pSha1->strData[pSha1->uPartialCount] = uPad;
    for (i = pSha1->uPartialCount + 1; i < 56; i++)
        pSha1->strData[i] = 0;

    pSha1->strData[56] = 0;
    pSha1->strData[57] = 0;
    pSha1->strData[58] = 0;
    pSha1->strData[59] = (u8)(pSha1->uCount >> 29);
    pSha1->strData[60] = (u8)(pSha1->uCount >> 21);
    pSha1->strData[61] = (u8)(pSha1->uCount >> 13);
    pSha1->strData[62] = (u8)(pSha1->uCount >> 5);
    pSha1->strData[63] = (u8)(pSha1->uCount << 3);
    _CryptSha1ProcessBlock(pSha1, pSha1->strData);

    _CryptSha1CopyHash(pSha1, pBuffer, uLength);
}
