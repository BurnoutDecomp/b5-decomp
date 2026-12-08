#include "SDKs/Packages/Lion/Final/eauk_common/Common/ElfHash.h"

s32 ELFHASH::BuildHash(const char* apString, char aSep)
{
    u32 lHash = 0;
    u32 lIndex = 0;
    u32 lTemp;

    while (apString[lIndex] != '\0' && aSep != apString[lIndex])
    {
        char lChr = apString[lIndex];

        if (lChr >= 'A' && lChr <= 'Z')
        {
            lChr = static_cast<char>(lChr + ('a' - 'A'));
        }

        // ARTIST 0x8290816C sign-extends the byte before adding it to the hash.
        lHash = (lHash << 4) + lChr;
        lTemp = lHash & 0xf0000000;
        if (lTemp != 0)
        {
            lHash ^= lTemp >> 24;
        }

        lHash &= ~lTemp;
        ++lIndex;
    }

    return static_cast<s32>(lHash);
}
