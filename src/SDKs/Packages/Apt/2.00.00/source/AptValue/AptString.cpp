#include "SDKs/Packages/Apt/2.00.00/source/AptValue/AptString.h"

#include <cstring>

// Reconstructed from BURNOUT_X360_ARTIST.XEX @ 0x82AD7918
//   (StringMembersIndex::in_word_set -- gperf perfect-hash recognizer for
//    AptString member/method names; called by AptString::objectMemberLookup)
//
// Faithful to the X360 pseudocode:
//   - length gate:  (len - 5) > 7  =>  reject  (5 <= len <= 12)
//   - hash:         asso_values[str[len-1]] + asso_values[str[0]] + len
//   - hash gate:    hash > 0x16  =>  reject
//   - lookup[hash] >= 0            : single keyword at wordlist[index]
//   - lookup[hash] in [-13, -1]    : empty slot  =>  reject
//   - lookup[hash] <= -14          : duplicate list; offset = -14 - lookup[hash],
//                                    base  = &wordlist[lookup[offset]],
//                                    count =  lookup[offset + 1]
// Both match paths do first-char compare then strcmp(str+1, name+1) and return
// the matching Entry*, else 0.

const struct StringMembersIndex::Entry*
StringMembersIndex::in_word_set(const char* lpcStr, unsigned int luLen)
{
    if (luLen >= MIN_WORD_LENGTH && luLen <= MAX_WORD_LENGTH)
    {
        const unsigned int key = hash(lpcStr, luLen);
        if (key <= MAX_HASH_VALUE)
        {
            const int index = lookup[key];
            if (index >= 0)
            {
                const char* keyword = wordlist[index].name;
                if (*lpcStr == *keyword && std::strcmp(lpcStr + 1, keyword + 1) == 0)
                    return &wordlist[index];
            }
            else if (index < -TOTAL_KEYWORDS)
            {
                const int descriptor = -1 - TOTAL_KEYWORDS - index;
                const Entry* entry = &wordlist[TOTAL_KEYWORDS + lookup[descriptor]];
                const Entry* end = entry - lookup[descriptor + 1];

                while (entry < end)
                {
                    const char* keyword = entry->name;
                    if (*lpcStr == *keyword && std::strcmp(lpcStr + 1, keyword + 1) == 0)
                        return entry;
                    ++entry;
                }
            }
        }
    }
    return 0;
}

// --- gperf hash (asso_values[] @ 0x82F72DF8) -----------------------------
// hash = asso_values[(unsigned char)str[len-1]] + asso_values[(unsigned char)str[0]] + len
// (gperf reduced the keyword set to just first-char + last-char + length.)
unsigned int
StringMembersIndex::hash(const char* lpcStr, unsigned int luLen)
{
    return asso_values[(unsigned char)lpcStr[luLen - 1]]
         + asso_values[(unsigned char)lpcStr[0]]
         + luLen;
}

// ===========================================================================
// gperf static data tables -- EXTRACTED from the decrypted X360 ARTIST.XEX
// .rdata (file_off = 0x3000 + vaddr - 0x82000000, big-endian):
//     asso_values[256] @ byte_82F72DF8   (per-byte hash contribution; default
//                                         23 == MAX_HASH_VALUE+1 sentinel)
//     lookup[23]       @ byte_82F79C08   (signed; direct slot >=0, empty/dup <0;
//                                         slots 12/13 and 18/19 double as the
//                                         {base,count} dup descriptors)
//     wordlist[13]     @ off_82F79BA0    (the 13 AptString method keywords; the
//                                         X360 payload is a 4-byte member id,
//                                         stored as nIndex)
// All 13 keywords were verified to resolve back to their own slot through the
// reconstructed in_word_set above (the dup-keyed pairs route correctly).
// ===========================================================================

const unsigned char StringMembersIndex::asso_values[256] =
{
    23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
    23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
    23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
    23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
    23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
    23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
    23, 23, 23,  0, 23, 10,  0,  0, 10,  0, 23, 23,  0, 23, 23, 23,
    23, 23, 14,  0,  0, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
    23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
    23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
    23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
    23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
    23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
    23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
    23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23,
    23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23
};

const signed char StringMembersIndex::lookup[23] =
{
      -1,   -1,   -1,   -1,   -1,    0,  -26,    3,   -1,    4,    5,    6,
     -12,   -2,   -1,    7,    8,   -1,   -3,   -2,    9,  -32,   12
};

const struct StringMembersIndex::Entry StringMembersIndex::wordlist[13] =
{
    /*  0 */ { "split",         AptString_split },
    /*  1 */ { "charAt",        AptString_charAt },
    /*  2 */ { "concat",        AptString_concat },
    /*  3 */ { "indexOf",       AptString_indexOf },
    /*  4 */ { "substring",     AptString_substring },
    /*  5 */ { "charCodeAt",    AptString_charCodeAt },
    /*  6 */ { "lastIndexOf",   AptString_lastIndexOf },
    /*  7 */ { "slice",         AptString_slice },
    /*  8 */ { "length",        AptString_length },
    /*  9 */ { "substr",        AptString_substr },
    /* 10 */ { "toLowerCase",   AptString_toLowerCase },
    /* 11 */ { "toUpperCase",   AptString_toUpperCase },
    /* 12 */ { "fromCharCode",  AptString_fromCharCode },
};
