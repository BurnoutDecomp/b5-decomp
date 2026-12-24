#pragma once

#include "types.hpp"

// GameShared/GameClasses/Containers/CgsHash16.h (DWARF: the class at :42, the table size at :28).
namespace CgsContainers
{
    const u32 KI_16BIT_HASH_LOOKUP_TABLE_SIZE = 256;

    struct CgsHash16
    {
        static u16 CalculateHash(void* lpData, u32 lnSize);   // :48, ARTIST 0x828155E0

    private:
        static u32 manHashTable[KI_16BIT_HASH_LOOKUP_TABLE_SIZE];   // :55, ARTIST 0x82F31500
    };
}
