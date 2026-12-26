#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"        // CgsCore::SPrintf
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CgsDev::StrStreamBase

// CgsResource::ID - a resource's identity: a single 64-bit hash. Bundles store one per resource entry +
// import; the loader/manager look resources up by it. The X360 spine matches this shape for this type.
//
// ARTIST 0x828D84A8 returns the low CRC32 zero-extended in its 64-bit result
// (clrldi r3,r11,32 at 0x828D8550; the empty-string tail also clears the upper
// bits). DecFIGS declares uint64_t HashString(const RwChar*). Keep this outlined
// byte-string entry point's unsigned result when it flows into a request's u64 ID.
// Construct/HashData API recovery remains outside this correction.

namespace CgsResource
{
    class ID
    {
        typedef u64 CHash;

    public:
        ID() {}

        // DWARF CgsResourceID.h:49: the name's hash (HashString takes the name's bytes here; DWARF
        // types it const RwChar*).
        void Construct(const char* lpcName) { mHash = HashString(reinterpret_cast<const u8*>(lpcName)); }

        u64  GetHash() const     { return mHash; }
        void SetHash(u64 luHash) { mHash = luHash; }

        static u64 HashString(const u8* lpString);   // original unsigned64 result, zero-extended CRC32

        friend bool operator==(ID lLeft, ID lRight) { return lLeft.mHash == lRight.mHash; }
        friend bool operator!=(ID lLeft, ID lRight) { return lLeft.mHash != lRight.mHash; }
        friend bool operator< (ID lLeft, ID lRight) { return lLeft.mHash <  lRight.mHash; }
        friend bool operator> (ID lLeft, ID lRight) { return lLeft.mHash >  lRight.mHash; }
        friend bool operator<=(ID lLeft, ID lRight) { return lLeft.mHash <= lRight.mHash; }
        friend bool operator>=(ID lLeft, ID lRight) { return lLeft.mHash >= lRight.mHash; }

    private:
        CHash mHash;
    };

    // DWARF CgsResourceID.h:265, header-inline: a resource ID as 16 lowercase hex digits, the most significant byte
    // first. ARTIST keeps one copy (0x826801F0, the sound unit's) and expands it at 0x826BF22C.
    inline CgsDev::StrStreamBase& operator<<(CgsDev::StrStreamBase& lLhs, ID lRhs)
    {
        char lacBuffer[32];
        u8* lpuInt = reinterpret_cast<u8*>(&lRhs);
        CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%02x%02x%02x%02x%02x%02x%02x%02x",
                         lpuInt[0], lpuInt[1], lpuInt[2], lpuInt[3], lpuInt[4], lpuInt[5], lpuInt[6], lpuInt[7]);
        lLhs << lacBuffer;
        return lLhs;
    }

    // CgsResourceID.cpp:86: the byte-swap hook the resource tables call for each ID (an empty body in the
    // X360 build; folded at ARTIST 0x8284CB38).
    void GtByteSwap(ID& lID);
}
