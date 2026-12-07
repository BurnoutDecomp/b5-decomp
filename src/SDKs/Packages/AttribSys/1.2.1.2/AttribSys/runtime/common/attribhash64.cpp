#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h"

#include <string.h>   // strlen (the NUL-terminated convenience form)

// Attrib::StringToKey -- the AttribSys text hash, reconstructed from
// BURNOUT_X360_ARTIST.XEX.
//   Attrib::StringToKey(const char*, u32, u64)  @ 0x82802940
//   Attrib::StringToKey(const char*)            @ 0x82805828 (strlen + seed wrapper)
//
// The X360 body @0x82802940 is Bob Jenkins' 1997 lookup8 64-bit hash ("hash64"):
// the 24-byte block loop feeds three 64-bit lanes seeded {level, level,
// 0x9E3779B97F4A7C13} through mix64 (the characteristic shift ladder
// 43/9/8/38/23/5/35/49/11/12/18/22 is verbatim in the asm), the tail switch
// folds the remaining 0..23 bytes in at the lookup8 byte positions, and the
// c-lane is returned. Every call site stages the same 64-bit seed
// 0xABCDEF00_11223344 (e.g. CgsAttribSys::AttribSysCollectionKey::GetHashKey
// @0x82805C20 builds it with lis/ori/insrdi into r5), which is how the
// AttributeKey.h declaration documents it.
//
// Hash-identity attestations (data-driven, this reconstruction verified
// against all of them):
//   hash64('boostparamsasset')          == 0xDA21657C48943FAC (WORLDVAULT class)
//   hash64('schema.vlt')/('schema.bin') == the schema DepN dependency ids
//   hash64('Attrib::Database')          == the schema's database ExportID
//   hash64('Attrib::DatabaseLoadData')  == gDatabaseType   0x0B38846845E9C175
//   hash64('Attrib::ClassLoadData')     == gClassType      0x2A7895AC4A876152
//   hash64('Attrib::CollectionLoadData')== gCollectionType 0xAD303B8F42B3307E
//   hash64('EA::Reflection::Float')     == the schema Definition mType fields
//
// The 32-bit ::Attribute::Key consumers use the low doubleword truncation of
// the same hash (CgsResource::ID::HashString @0x828D84A8 ends clrldi r3,32).
namespace Attrib
{
// lookup8's mix64 macro (Bob Jenkins): a macro in the original (DWARF lists no Mix64 function and ARTIST's
// loop at 0x82802970 is the ladder inline, not a call). The X360 body is the ladder unrolled over r-register
// triples.
#define ATTRIB_MIX64(a, b, c) \
    { \
        a -= b; a -= c; a ^= (c >> 43); \
        b -= c; b -= a; b ^= (a << 9); \
        c -= a; c -= b; c ^= (b >> 8); \
        a -= b; a -= c; a ^= (c >> 38); \
        b -= c; b -= a; b ^= (a << 23); \
        c -= a; c -= b; c ^= (b >> 5); \
        a -= b; a -= c; a ^= (c >> 35); \
        b -= c; b -= a; b ^= (a << 49); \
        c -= a; c -= b; c ^= (b >> 11); \
        a -= b; a -= c; a ^= (c >> 12); \
        b -= c; b -= a; b ^= (a << 18); \
        c -= a; c -= b; c ^= (b >> 22); \
    }

// @ 0x82802940 -- the full 64-bit hash, Jenkins' lookup8 `hash64(k, length, level)` (PS3 DWARF
// attribhash64.cpp:57, `Attrib::hash64(const uint8_t*, unsigned int, uint64_t)`; locals len / a / b / c at
// :59 / :60). The 64-bit seed (`initval`) is staged 0xABCDEF0011223344 at every site. `k` is the parameter
// itself (advanced in place), as in the original: a copy of it in a local changes the register allocation. Each lane gathers its eight bytes
// with `+` (the original's `k[0] + ((ub8)k[1] << 8) + ...`), which the XDK builds as the add / shift ladder
// ARTIST has at 0x82802978.. (a `|` gather gives the or-form instead).
u64 StringToKey64(const u8* k, u32 length, u64 initval)
{
    u32 len = length;
    u64 a = initval;
    u64 b = initval;
    u64 c = 0x9E3779B97F4A7C13ull;

    while (len >= 24)
    {
        a += (k[0] + (static_cast<u64>(k[1]) << 8) + (static_cast<u64>(k[2]) << 16) + (static_cast<u64>(k[3]) << 24)
              + (static_cast<u64>(k[4]) << 32) + (static_cast<u64>(k[5]) << 40) + (static_cast<u64>(k[6]) << 48)
              + (static_cast<u64>(k[7]) << 56));
        b += (k[8] + (static_cast<u64>(k[9]) << 8) + (static_cast<u64>(k[10]) << 16) + (static_cast<u64>(k[11]) << 24)
              + (static_cast<u64>(k[12]) << 32) + (static_cast<u64>(k[13]) << 40) + (static_cast<u64>(k[14]) << 48)
              + (static_cast<u64>(k[15]) << 56));
        c += (k[16] + (static_cast<u64>(k[17]) << 8) + (static_cast<u64>(k[18]) << 16) + (static_cast<u64>(k[19]) << 24)
              + (static_cast<u64>(k[20]) << 32) + (static_cast<u64>(k[21]) << 40) + (static_cast<u64>(k[22]) << 48)
              + (static_cast<u64>(k[23]) << 56));
        ATTRIB_MIX64(a, b, c);
        k += 24;
        len -= 24;
    }

    // Tail: fold the original length into c, then the trailing 0..23 bytes at
    // the lookup8 positions (bytes 16..22 land in c shifted one byte up).
    c += length;
    switch (len)
    {
        case 23: c += static_cast<u64>(k[22]) << 56; // fall through
        case 22: c += static_cast<u64>(k[21]) << 48; // fall through
        case 21: c += static_cast<u64>(k[20]) << 40; // fall through
        case 20: c += static_cast<u64>(k[19]) << 32; // fall through
        case 19: c += static_cast<u64>(k[18]) << 24; // fall through
        case 18: c += static_cast<u64>(k[17]) << 16; // fall through
        case 17: c += static_cast<u64>(k[16]) << 8;  // fall through
        case 16: b += static_cast<u64>(k[15]) << 56; // fall through
        case 15: b += static_cast<u64>(k[14]) << 48; // fall through
        case 14: b += static_cast<u64>(k[13]) << 40; // fall through
        case 13: b += static_cast<u64>(k[12]) << 32; // fall through
        case 12: b += static_cast<u64>(k[11]) << 24; // fall through
        case 11: b += static_cast<u64>(k[10]) << 16; // fall through
        case 10: b += static_cast<u64>(k[9]) << 8;   // fall through
        case 9:  b += k[8];                          // fall through
        case 8:  a += static_cast<u64>(k[7]) << 56;  // fall through
        case 7:  a += static_cast<u64>(k[6]) << 48;  // fall through
        case 6:  a += static_cast<u64>(k[5]) << 40;  // fall through
        case 5:  a += static_cast<u64>(k[4]) << 32;  // fall through
        case 4:  a += static_cast<u64>(k[3]) << 24;  // fall through
        case 3:  a += static_cast<u64>(k[2]) << 16;  // fall through
        case 2:  a += static_cast<u64>(k[1]) << 8;   // fall through
        case 1:  a += k[0];                          // fall through
        case 0:  break;
    }
    ATTRIB_MIX64(a, b, c);
    return c;
}
#undef ATTRIB_MIX64

// The StringToKey forms declared in AttributeKey.h. ⭐ These used to narrow the hash with
// an explicit `static_cast<::Attribute::Key>` and a comment calling that "exactly what the
// 32-bit consumers do". The X360 body does no such thing -- @0x82805828 tail-calls the
// 64-bit hash and returns r3 whole -- and the narrowing broke every collection-key resolve
// built from a name string (all 65 of DirectorResourceManager::Prepare's shot groups).
// See the correction note on the declarations. Consumers that really do want 32 bits now
// narrow at their own call site, where it is visible.
u64 StringToKey(const char* lpcText, u32 luLength, u64 luSeed)
{
    return StringToKey64(reinterpret_cast<const u8*>(lpcText), luLength, luSeed);
}

// ARTIST 0x82805828 checks for null and empty keys before hashing.
u64 StringToKey(const char* lpcText)
{
    if (lpcText && lpcText[0] != '\0')
        return StringToKey64(reinterpret_cast<const u8*>(lpcText), static_cast<u32>(strlen(lpcText)), KU_ATTRIB_STRING_TO_KEY_SEED);
    return 0;
}
}
