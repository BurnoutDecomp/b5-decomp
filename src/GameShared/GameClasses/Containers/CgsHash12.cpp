#include "types.hpp"

// Reconstructed from BURNOUT_X360_ARTIST.XEX @ 0x82815570
//   (CgsContainers::CgsHash12::CalculateHash)
//
// Behaviour-faithful to the X360 pseudocode/asm.
// This is a 12-bit hash (CRC-12 variant) processing 4 bits (a nibble) at a time.
// It uses a 16-entry table at VA 0x82F314C0.
//
// If the input length count == 0, the function early-outs and returns the
// initial hash value 4095 (0xFFF).

namespace CgsContainers
{
    namespace CgsHash12
    {
        namespace
        {
            // Extracted from BURNOUT_X360_ARTIST.XEX @ 0x82F314C0
            const u32 kHash12Table[16] = {
                0,      // 0x000
                641,    // 0x281
                1282,   // 0x502
                1923,   // 0x783
                2564,   // 0xA04
                2181,   // 0x885
                3846,   // 0xF06
                3463,   // 0xD87
                3079,   // 0xC07
                3718,   // 0xE86
                2309,   // 0x905
                2948,   // 0xB84
                1539,   // 0x603
                1154,   // 0x482
                769,    // 0x301
                384     // 0x180
            };
        }

        u32 CalculateHash(void* lpData, u32 lnSize)
        {
            u32 lnHash = 0xFFFu;
            u32 i;
            char* lpcCurrentChar = static_cast<char*>(lpData);
            for (i = 0; i < lnSize; ++i, ++lpcCurrentChar)
            {
                lnHash = (lnHash >> 4) ^ kHash12Table[(lnHash ^ *lpcCurrentChar) & 0xFu];
                lnHash = (lnHash >> 4) ^ kHash12Table[(lnHash ^ static_cast<char>(*lpcCurrentChar >> 4)) & 0xFu];
            }
            return lnHash;
        }
    }
}
