#include "types.hpp"

// The generator state: six words, zero until SNDSYSI_init seeds them (ARTIST 0x832776E8).
u32 SNDIrandseed[6];

// ARTIST iSNDrandom 0x82B74490 (the audio MAP lists ?iSNDrandom@@YAIXZ in the rwaudiocore_9 object, the one that holds
// SNDSYS_leavecritical and iSNDsin, while the AEMS update callbacks that call it are in the rwaudiocore_aems object).
// It is a separate translation unit from sndaems.cpp: its callers SNDAEMSI_updaterandom / updaterandomshuffle /
// updaterandomweighted keep their state in saved registers across the call, which the XDK only does when the callee is
// not defined in the caller's translation unit.
u32 iSNDrandom()
{
    // Six-word lagged accumulator: the state words are added right to left with a hand-written carry,
    // then incremented. ARTIST 0x82B74490 reads and writes the six words at 0x832776E8..0x832776FC, the audio MAP's
    // SNDIrandseed (SNDSYSI_init fills it from SNDIrandseedorig), and the x64 build (sub_140929A30) uses the same
    // seed words.

    const u32 luWord5 = SNDIrandseed[5];
    const u32 luWord4 = SNDIrandseed[4];
    const u32 luSum4 = luWord4 + luWord5;
    u32 luCarry = (luSum4 < luWord5 || luSum4 < luWord4) ? 1u : 0u;
    SNDIrandseed[4] = luSum4;

    const u32 luWord3 = SNDIrandseed[3];
    const u32 luSum3 = luWord3 + luSum4 + luCarry;
    luCarry = luSum3 < luWord3;
    SNDIrandseed[5] = luWord5 + 1;
    SNDIrandseed[3] = luSum3;

    const u32 luWord2 = SNDIrandseed[2];
    const u32 luSum2 = luWord2 + luSum3 + luCarry;
    luCarry = luSum2 < luWord2;
    SNDIrandseed[2] = luSum2;

    const u32 luWord1 = SNDIrandseed[1];
    const u32 luSum1 = luWord1 + luSum2 + luCarry;
    luCarry = luSum1 < luWord1;
    SNDIrandseed[1] = luSum1;

    const u32 luSum0 = SNDIrandseed[0] + luSum1 + luCarry;
    SNDIrandseed[0] = luSum0;

    if (luWord5 + 1 != 0)
        return luSum0;
    SNDIrandseed[4] = luSum4 + 1;
    if (SNDIrandseed[4] != 0)
        return luSum0;
    SNDIrandseed[3] = luSum3 + 1;
    if (SNDIrandseed[3] != 0)
        return luSum0;
    SNDIrandseed[2] = luSum2 + 1;
    if (SNDIrandseed[2] != 0)
        return luSum0;
    SNDIrandseed[1] = luSum1 + 1;
    if (SNDIrandseed[1] != 0)
        return luSum0;
    SNDIrandseed[0] = luSum0 + 1;
    return luSum0 + 1;
}

// ARTIST iSNDsin 0x82B74688 (112 B, C++ linkage ?iSNDsin@@YAHH@Z in rwaudiocore_9).
// Quarter-wave 16-bit unsigned sine lookup table at ARTIST 0x82F881A0..0x82F883A2 (257 entries,
// spanning indices 0..256 from 0x0000 to 0xFFFF for quadrant reflection at 256 - index).
static const u16 kauSinQuarterTable[257] =
{
    0x0000u, 0x0192u, 0x0324u, 0x04B6u, 0x0648u, 0x07DAu, 0x096Cu, 0x0AFEu, 0x0C8Fu, 0x0E21u, 0x0FB2u, 0x1144u, 0x12D5u, 0x1466u, 0x15F6u, 0x1787u,
    0x1917u, 0x1AA7u, 0x1C37u, 0x1DC7u, 0x1F56u, 0x20E5u, 0x2273u, 0x2402u, 0x2590u, 0x271Du, 0x28AAu, 0x2A37u, 0x2BC4u, 0x2D50u, 0x2EDBu, 0x3066u,
    0x31F1u, 0x337Bu, 0x3505u, 0x368Eu, 0x3817u, 0x399Fu, 0x3B26u, 0x3CADu, 0x3E33u, 0x3FB9u, 0x413Eu, 0x42C3u, 0x4447u, 0x45CAu, 0x474Du, 0x48CEu,
    0x4A50u, 0x4BD0u, 0x4D50u, 0x4ECFu, 0x504Du, 0x51CAu, 0x5347u, 0x54C3u, 0x563Eu, 0x57B8u, 0x5931u, 0x5AAAu, 0x5C22u, 0x5D98u, 0x5F0Eu, 0x6083u,
    0x61F7u, 0x636Au, 0x64DCu, 0x664Du, 0x67BDu, 0x692Du, 0x6A9Bu, 0x6C08u, 0x6D74u, 0x6EDFu, 0x7049u, 0x71B1u, 0x7319u, 0x7480u, 0x75E5u, 0x774Au,
    0x78ADu, 0x7A0Fu, 0x7B70u, 0x7CD0u, 0x7E2Eu, 0x7F8Bu, 0x80E7u, 0x8242u, 0x839Cu, 0x84F4u, 0x864Bu, 0x87A1u, 0x88F5u, 0x8A48u, 0x8B9Au, 0x8CEAu,
    0x8E39u, 0x8F87u, 0x90D3u, 0x921Eu, 0x9368u, 0x94B0u, 0x95F6u, 0x973Cu, 0x987Fu, 0x99C2u, 0x9B02u, 0x9C42u, 0x9D7Fu, 0x9EBCu, 0x9FF6u, 0xA12Fu,
    0xA267u, 0xA39Du, 0xA4D2u, 0xA605u, 0xA736u, 0xA866u, 0xA994u, 0xAAC0u, 0xABEBu, 0xAD14u, 0xAE3Bu, 0xAF61u, 0xB085u, 0xB1A8u, 0xB2C8u, 0xB3E7u,
    0xB504u, 0xB620u, 0xB73Au, 0xB852u, 0xB968u, 0xBA7Cu, 0xBB8Fu, 0xBCA0u, 0xBDAEu, 0xBEBCu, 0xBFC7u, 0xC0D0u, 0xC1D8u, 0xC2DEu, 0xC3E2u, 0xC4E3u,
    0xC5E4u, 0xC6E2u, 0xC7DEu, 0xC8D8u, 0xC9D1u, 0xCAC7u, 0xCBBBu, 0xCCAEu, 0xCD9Fu, 0xCE8Du, 0xCF7Au, 0xD064u, 0xD14Du, 0xD233u, 0xD318u, 0xD3FAu,
    0xD4DBu, 0xD5B9u, 0xD695u, 0xD770u, 0xD848u, 0xD91Eu, 0xD9F2u, 0xDAC4u, 0xDB94u, 0xDC61u, 0xDD2Du, 0xDDF6u, 0xDEBEu, 0xDF83u, 0xE046u, 0xE106u,
    0xE1C5u, 0xE282u, 0xE33Cu, 0xE3F4u, 0xE4AAu, 0xE55Eu, 0xE60Fu, 0xE6BEu, 0xE76Bu, 0xE816u, 0xE8BFu, 0xE965u, 0xEA09u, 0xEAABu, 0xEB4Bu, 0xEBE8u,
    0xEC83u, 0xED1Cu, 0xEDB2u, 0xEE46u, 0xEED8u, 0xEF68u, 0xEFF5u, 0xF080u, 0xF109u, 0xF18Fu, 0xF213u, 0xF294u, 0xF314u, 0xF391u, 0xF40Bu, 0xF484u,
    0xF4FAu, 0xF56Du, 0xF5DEu, 0xF64Du, 0xF6BAu, 0xF724u, 0xF78Bu, 0xF7F1u, 0xF853u, 0xF8B4u, 0xF912u, 0xF96Eu, 0xF9C7u, 0xFA1Eu, 0xFA73u, 0xFAC5u,
    0xFB14u, 0xFB61u, 0xFBACu, 0xFBF5u, 0xFC3Bu, 0xFC7Eu, 0xFCBFu, 0xFCFEu, 0xFD3Au, 0xFD74u, 0xFDABu, 0xFDE0u, 0xFE13u, 0xFE43u, 0xFE70u, 0xFE9Bu,
    0xFEC4u, 0xFEEAu, 0xFF0Eu, 0xFF2Fu, 0xFF4Eu, 0xFF6Au, 0xFF84u, 0xFF9Cu, 0xFFB1u, 0xFFC3u, 0xFFD3u, 0xFFE1u, 0xFFECu, 0xFFF4u, 0xFFFBu, 0xFFFEu,
    0xFFFFu
};

int iSNDsin(int aiAngle)
{
    const int liIndex = aiAngle & 0xFF;
    const int liQuadrant = (aiAngle >> 8) & 3;
    if (liQuadrant == 0)
    {
        return kauSinQuarterTable[liIndex];
    }
    if (liQuadrant == 1)
    {
        return kauSinQuarterTable[256 - liIndex];
    }
    if (liQuadrant == 2)
    {
        return -static_cast<int>(kauSinQuarterTable[liIndex]);
    }
    return -static_cast<int>(kauSinQuarterTable[256 - liIndex]);
}
