#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"

#define CGS_ARTIST_FLAGSET_FILE "..\\..\\..\\GameShared\\GameClasses\\Containers/CgsFlagSet.h"

namespace CgsContainers
{
    template <typename T>
    class FlagSet
    {
    protected:
        T muFlags;

    public:
        // Bits are named by INDEX: the PS3's copies of IsBitSet (0x11E24C: `sraw r3, flags, luIndex`, bit 0) and UnSetBit
        // (0x3968CC: `rotlw -2, luIndex`) show it, and open with the range assert below (:109 / :145). Every ARTIST caller passes
        // a constant, so the test folds, but it counts in the caller's code.
        void Clear() { muFlags = 0; }

        const bool IsBitSet(u32 luIndex) const
        {
            CGS_ASSERT_AT(luIndex >= 0 && luIndex < (sizeof(muFlags)*8), "luIndex >= 0 && luIndex < (sizeof(muFlags)*8)", CGS_ARTIST_FLAGSET_FILE, 109);
            return (muFlags & (1 << luIndex)) != 0;
        }
        void SetBit(u32 luIndex)
        {
            CGS_ASSERT_AT(luIndex >= 0 && luIndex < (sizeof(muFlags)*8), "luIndex >= 0 && luIndex < (sizeof(muFlags)*8)", CGS_ARTIST_FLAGSET_FILE, 127);
            muFlags |= (1 << luIndex);
        }
        void UnSetBit(u32 luIndex)
        {
            CGS_ASSERT_AT(luIndex >= 0 && luIndex < (sizeof(muFlags)*8), "luIndex >= 0 && luIndex < (sizeof(muFlags)*8)", CGS_ARTIST_FLAGSET_FILE, 145);
            muFlags &= ~(1 << luIndex);
        }
        T GetBit(u32 luIndex) const { return (muFlags & (1 << luIndex)); }
        void SetBitTo(u32 luIndex, bool lbValue) { if (lbValue) SetBit(luIndex); else UnSetBit(luIndex); }
        bool IsZero() const { return muFlags == 0; }
        bool IsFull() const { return muFlags == ~T(0); }
        bool IsFullUpTo(u32 num) const { return (muFlags & num) == num; }

        T& GetFlags() { return muFlags; }
    };
}
