#pragma once

// ----------------------------------------------------------------------------
// StringMembersIndex
//
// gperf-generated perfect-hash recognizer for the JavaScript-style member /
// method names exposed by EA's Apt SDK type AptString (the ActionScript
// "String" object). The single member StringMembersIndex::in_word_set() is the
// classic gperf %struct-type "in_word_set" entry point; AptString::objectMemberLookup
// calls it to resolve a member name (e.g. "charAt", "concat", "substring",
// "length") to its descriptor entry.
//
// This is GENERATED code: gperf names (StringMembersIndex, in_word_set, hash,
// wordlist, lookup, asso_values, Entry) are preserved verbatim per the naming
// convention's "generated/external API" exception -- they are NOT renamed to the
// Brn/Cgs PascalCase scheme. The class is just a namespace gperf emits to scope
// the recognizer (gperf `%define class-name StringMembersIndex`).
//
// Shape derived from the X360 pseudocode at 0x82AD7918 (the DWARF and LegacySrc
// reference have no source for this TU). The keyword set is the AptString method
// table
// (charAt, charCodeAt, concat, fromCharCode, indexOf, lastIndexOf, slice,
// split, substr, substring, toLowerCase, toUpperCase) -- 12 methods + 1 more
// keyword ("length") == TOTAL_KEYWORDS 13 (proven by the duplicate-list pivot
// `v4 >= -13` / `v10 = -14 - v4`).
//
// gperf parameters recovered from the binary:
//     TOTAL_KEYWORDS  = 13      (lookup-table duplicate pivot: -1 - 13 - v4)
//     MIN_WORD_LENGTH = 5       ( (len - 5) > 7  =>  5 <= len <= 12 )
//     MAX_WORD_LENGTH = 12
//     MIN_HASH_VALUE  = (lo bound; exact value not in pseudocode)
//     MAX_HASH_VALUE  = 22      ( v3 > 0x16 => reject )
//
// ARTIST 0x82AFCAEC reads the signed 32-bit method ID at entry offset +4.
class StringMembersIndex
{
public:
    enum
    {
        TOTAL_KEYWORDS  = 13,
        MIN_WORD_LENGTH = 5,
        MAX_WORD_LENGTH = 12,
        MIN_HASH_VALUE  = 0,    // provisional: lower bound not pinned by pseudocode
        MAX_HASH_VALUE  = 22    // 0x16
    };

    enum MemberIndex
    {
        AptString_length = 1,
        AptString_charAt = 2,
        AptString_charCodeAt = 3,
        AptString_concat = 4,
        AptString_fromCharCode = 5,
        AptString_indexOf = 6,
        AptString_lastIndexOf = 7,
        AptString_slice = 8,
        AptString_split = 9,
        AptString_substr = 10,
        AptString_substring = 11,
        AptString_toLowerCase = 12,
        AptString_toUpperCase = 13
    };

    struct Entry
    {
        const char* name;
        int nIndex;
    };

    static const struct Entry* in_word_set(const char* lpcStr, unsigned int luLen);

private:
    static inline unsigned int hash(const char* lpcStr, unsigned int luLen);

    // ARTIST association, hash and word tables at 0x82F72DF8, 0x82F79C08 and 0x82F79BA0.
    static const unsigned char asso_values[256];
    static const signed char   lookup[];
    static const struct Entry  wordlist[];
};