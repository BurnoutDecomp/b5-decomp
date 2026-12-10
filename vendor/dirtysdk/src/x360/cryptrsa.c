// DirtySDK 5.5.3 native RSA (DecFIGS core/source/crypt/cryptrsa.c), ARTIST 0x82B41C28..0x82B42320.
// DirtySDK is C: the unit is a C source with DWARF's static helpers (_Addition, _Subtract, _BitTest,
// _Multiply, _ToWords, _FromWords, _Exponentiate) and their locals; ARTIST inlines the first
// four into _Multiply and _Exponentiate.
#include "cryptrsa.h"
#include "dirtylib.h"
#include <stddef.h>
#include <string.h>

extern u32 NetTick(void);

CGS_STATIC_ASSERT((sizeof(CryptRSAT) == 1304), "ARTIST RSA context extent");
CGS_STATIC_ASSERT((offsetof(CryptRSAT, iKeyModSize) == 1024), "ARTIST RSA modulus size");
CGS_STATIC_ASSERT((offsetof(CryptRSAT, KeyModData) == 1028), "ARTIST RSA modulus");
CGS_STATIC_ASSERT((offsetof(CryptRSAT, iKeyExpSize) == 1160), "ARTIST RSA exponent size");
CGS_STATIC_ASSERT((offsetof(CryptRSAT, KeyExpData) == 1164), "ARTIST RSA exponent");

// cryptrsa.c:78
static s32 _Addition(u16* pResult, s32 iWidth, u16* pAdd1, u16* pAdd2)
{
    u32 uAccum;

    uAccum = 0;
    pAdd1 += iWidth;
    pAdd2 += iWidth;
    pResult += iWidth;
    for (; iWidth > 0; iWidth--)
    {
        uAccum += *--pAdd1 + *--pAdd2;
        *--pResult = (u16)uAccum;
        uAccum >>= 16;
    }
    return (s32)uAccum;
}

// cryptrsa.c:118
static s32 _Subtract(u16* pResult, s32 iWidth, u16* pSub1, u16* pSub2)
{
    u32 uAccum;

    pResult += iWidth;
    pSub1 += iWidth;
    pSub2 += iWidth;
    uAccum = 0;
    for (; iWidth > 0; iWidth--)
    {
        uAccum = *--pSub1 - *--pSub2 - uAccum;
        *--pResult = (u16)uAccum;
        uAccum = (uAccum >> 16) & 1;
    }
    return (s32)uAccum;
}

// cryptrsa.c:157
static s32 _BitTest(u16* pValue, s32 iWidth, s32 iBit)
{
    s32 iStep;
    s32 iWeight;
    s32 iOffset;
    u16 uResult;

    iStep = iBit / 16;
    iWeight = iBit - (iStep * 16);
    iOffset = ((iWidth * 16) - iBit - 1) / 16;
    uResult = (u16)(pValue[iOffset] & (1 << iWeight));
    return uResult != 0;
}

// cryptrsa.c:188
static void _Multiply(u16* pResult, s32 iWidth, u16* pMul1, u16* pMul2, u16* pMod)
{
    s32 iCount;
    s32 iCarry;
    u16 Temp1[256];
    u16 Temp2[256];
    u16* pCur;
    u16* pAlt;

    pCur = Temp1;
    pAlt = Temp2;
    memset(Temp1, 0, iWidth * sizeof(u16));
    for (iCount = (iWidth * 16) - 1; iCount >= 0; iCount--)
    {
        iCarry = _Addition(pCur, iWidth, pCur, pCur);
        if ((_Subtract(pAlt, iWidth, pCur, pMod) == 0) || (iCarry != 0))
        {
            u16* pSwap = pCur;
            pCur = pAlt;
            pAlt = pSwap;
        }
        if (_BitTest(pMul1, iWidth, iCount) != 0)
        {
            iCarry = _Addition(pCur, iWidth, pCur, pMul2);
            if ((_Subtract(pAlt, iWidth, pCur, pMod) == 0) || (iCarry != 0))
            {
                u16* pSwap = pCur;
                pCur = pAlt;
                pAlt = pSwap;
            }
        }
    }
    memcpy(pResult, pCur, iWidth * sizeof(u16));
}

// cryptrsa.c:250
static s32 _ToWords(u16* pResult, s32 iWidth, const u8* pSource, s32 iLength)
{
    s32 iFullWordCount;
    s32 iWordCount;

    iFullWordCount = iLength / 2;
    iWordCount = (iLength + 1) / 2;
    if (iWidth < 0)
    {
        iWidth = iWordCount;
    }
    for (; iWidth > iWordCount; iWidth--)
    {
        *pResult++ = 0;
    }
    if (iFullWordCount != iWordCount)
    {
        *pResult++ = *pSource++;
        iWidth--;
    }
    for (; iWidth > 0; iWidth--, pSource += 2)
    {
        *pResult++ = (u16)((pSource[0] << 8) | pSource[1]);
    }
    return iWordCount;
}

// cryptrsa.c:295
static void _FromWords(const u16* pSource, s32 iWidth, u8* pResult, s32 iLength)
{
    s32 iFullWordCount;

    iFullWordCount = iLength / 2;
    pSource += iWidth - iFullWordCount;
    for (; iFullWordCount > 0; iFullWordCount--)
    {
        *pResult++ = (u8)(*pSource >> 8);
        *pResult++ = (u8)*pSource++;
    }
}

// cryptrsa.c:331
static void _Exponentiate(u8* pResult, u8* pPowerof, const u8* pModulus, s32 iModSize,
                          const u8* pExponent, s32 iExpSize)
{
    s32 iIndex;
    s32 iWidth;
    u32 uExponent;
    u16 Modulus[256];
    u16 Powerof[256];
    u16 Accumul[256];

    iWidth = _ToWords(Modulus, -1, pModulus, iModSize);
    _ToWords(Powerof, -1, pPowerof, iModSize);
    uExponent = 0;
    for (iIndex = 0; iIndex < iExpSize; iIndex++)
    {
        uExponent = (uExponent << 8) | pExponent[iIndex];
    }
    if (uExponent == 3)
    {
        _Multiply(Accumul, iWidth, Powerof, Powerof, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Powerof, Modulus);
    }
    else if (uExponent == 17)
    {
        _Multiply(Accumul, iWidth, Powerof, Powerof, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Accumul, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Accumul, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Accumul, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Powerof, Modulus);
    }
    else if (uExponent == 65537)
    {
        _Multiply(Accumul, iWidth, Powerof, Powerof, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Accumul, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Accumul, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Accumul, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Accumul, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Accumul, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Accumul, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Accumul, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Accumul, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Accumul, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Accumul, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Accumul, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Accumul, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Accumul, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Accumul, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Accumul, Modulus);
        _Multiply(Accumul, iWidth, Accumul, Powerof, Modulus);
    }
    else
    {
        NetPrintfCode("cryptrsa: warning; executing general case code, which is likely to be slow\n");
        memset(Accumul, 0, sizeof(Accumul));
        Accumul[iWidth - 1] = 1;
        for (; uExponent != 0; uExponent >>= 1)
        {
            if ((uExponent & 1) != 0)
            {
                _Multiply(Accumul, iWidth, Accumul, Powerof, Modulus);
            }
            _Multiply(Powerof, iWidth, Powerof, Powerof, Modulus);
        }
    }
    _FromWords(Accumul, iWidth, pResult, iModSize);
}

// cryptrsa.c:438
void CryptRSAInit(CryptRSAT* pState, const u8* pModulus, s32 iModSize, const u8* pExponent,
                  s32 iExpSize)
{
    pState->iKeyModSize = iModSize;
    pState->iKeyExpSize = iExpSize;
    memcpy(pState->KeyModData, pModulus, iModSize);
    memcpy(pState->KeyExpData, pExponent, iExpSize);
}

// cryptrsa.c:463
void CryptRSAInitMaster(CryptRSAT* pState, const u8* pMaster, s32 iMasterLen)
{
    s32 iIndex;
    u32 uRandom;

    uRandom = NetTick();
    for (iIndex = 0; iIndex < pState->iKeyModSize; iIndex++)
    {
        pState->EncryptBlock[iIndex] = ((1 << (iIndex & 31)) & uRandom) != 0;
    }
    for (iIndex = 0; iIndex < pState->iKeyModSize; iIndex++)
    {
        u8 uValue = pState->EncryptBlock[iIndex];

        do
        {
            uRandom = 69069u * (uRandom + 1);
            uValue = (u8)(uValue ^ uRandom);
        } while (uValue == 0);
        pState->EncryptBlock[iIndex] = uValue;
    }
    pState->EncryptBlock[0] = 0;
    pState->EncryptBlock[1] = 2;
    // FAKEMATCH: DWARF lists no local for this tail; CryptRSAInitMaster was exact (0x82B42230, 220 B) on x360 c3aaa1011 only with this offset temporary, and the plain form scores 85.0 (232 B). Kept until a faithful form passes both checks.
    {
        s32 offset = pState->iKeyModSize - iMasterLen;

        pState->EncryptBlock[offset - 1] = 0;
        memcpy(pState->EncryptBlock + offset, pMaster, iMasterLen);
    }
}

// cryptrsa.c:515
void CryptRSAInitSignature(CryptRSAT* pState, const u8* pSig, s32 iSigLen)
{
    memcpy(pState->EncryptBlock, pSig, iSigLen);
}

// cryptrsa.c:534
void CryptRSAEncrypt(CryptRSAT* pState)
{
    _Exponentiate(pState->EncryptBlock, pState->EncryptBlock, pState->KeyModData,
                  pState->iKeyModSize, pState->KeyExpData, pState->iKeyExpSize);
}
