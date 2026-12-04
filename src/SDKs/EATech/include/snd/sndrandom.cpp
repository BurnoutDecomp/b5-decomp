#include "types.hpp"

// ARTIST iSNDrandom 0x82B74490 (the audio MAP lists ?iSNDrandom@@YAIXZ in the rwaudiocore_9 object, the one that holds
// SNDSYS_leavecritical and iSNDsin, while the AEMS update callbacks that call it are in the rwaudiocore_aems object).
// It is a separate translation unit from sndaems.cpp: its callers SNDAEMSI_updaterandom / updaterandomshuffle /
// updaterandomweighted keep their state in saved registers across the call, which the XDK only does when the callee is
// not defined in the caller's translation unit.
extern "C" u32 iSNDrandom()
{
    // Six-word lagged accumulator: the state words are added right to left with a hand-written carry,
    // then incremented. ARTIST 0x82B74490 reads and writes the six words at 0x832776E8..0x832776FC, and
    // the x64 build (sub_140929A30) uses the same seed words.
    static u32 sauState[6] =
    {
        0xF22D0E56u, 0x883126E9u, 0xC624DD2Fu,
        0x0702C49Cu, 0x9E353F7Du, 0x6FDF3B64u
    };

    const u32 luWord5 = sauState[5];
    const u32 luWord4 = sauState[4];
    const u32 luSum4 = luWord4 + luWord5;
    u32 luCarry = (luSum4 < luWord5 || luSum4 < luWord4) ? 1u : 0u;
    sauState[4] = luSum4;

    const u32 luWord3 = sauState[3];
    const u32 luSum3 = luWord3 + luSum4 + luCarry;
    luCarry = luSum3 < luWord3;
    sauState[5] = luWord5 + 1;
    sauState[3] = luSum3;

    const u32 luWord2 = sauState[2];
    const u32 luSum2 = luWord2 + luSum3 + luCarry;
    luCarry = luSum2 < luWord2;
    sauState[2] = luSum2;

    const u32 luWord1 = sauState[1];
    const u32 luSum1 = luWord1 + luSum2 + luCarry;
    luCarry = luSum1 < luWord1;
    sauState[1] = luSum1;

    const u32 luSum0 = sauState[0] + luSum1 + luCarry;
    sauState[0] = luSum0;

    if (luWord5 + 1 != 0)
        return luSum0;
    sauState[4] = luSum4 + 1;
    if (sauState[4] != 0)
        return luSum0;
    sauState[3] = luSum3 + 1;
    if (sauState[3] != 0)
        return luSum0;
    sauState[2] = luSum2 + 1;
    if (sauState[2] != 0)
        return luSum0;
    sauState[1] = luSum1 + 1;
    if (sauState[1] != 0)
        return luSum0;
    sauState[0] = luSum0 + 1;
    return luSum0 + 1;
}
