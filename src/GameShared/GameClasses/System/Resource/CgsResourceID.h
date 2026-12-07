#pragma once

#include "types.hpp"

// CgsResource::ID - a resource's identity: a single 64-bit hash. Bundles store one per resource entry +
// import; the loader/manager look resources up by it. Shape taken from the LegacySrc partial source
// (GameShared/GameClasses/System/Resource/CgsResourceID.h), which the X360 spine matches for this type.
//
// ARTIST 0x828D84A8 returns the low CRC32 zero-extended in its 64-bit result
// (clrldi r3,r11,32 at 0x828D8550; the empty-string tail also clears the upper
// bits). DecFIGS declares uint64_t HashString(const RwChar*). Keep this outlined
// byte-string entry point's unsigned result when it flows into a request's u64 ID.
// Construct/HashData API recovery remains outside this correction.

namespace CgsDev { struct StrStreamBase; }

namespace CgsResource
{
    class ID
    {
        typedef u64 CHash;

    public:
        ID() {}

        // DWARF CgsResourceID.h:49 / LegacySrc :114: the name's hash (HashString takes the name's bytes
        // here; DWARF types it const RwChar*).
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

    // @ 0x826801F0 -- stream-insert a resource ID into a CgsDev::StrStreamBase as 16 lowercase
    // hex digits (the 64-bit hash, most-significant byte first). Bodied in CgsResourceID.cpp.
    CgsDev::StrStreamBase& operator<<(CgsDev::StrStreamBase& lStream, ID lId);

    // CgsResourceID.cpp:86: the byte-swap hook the resource tables call for each ID (an empty body in the
    // X360 build; folded at ARTIST 0x8284CB38).
    void GtByteSwap(ID& lID);
}
