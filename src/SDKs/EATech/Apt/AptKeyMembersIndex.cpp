#include <cstddef>
#include <cstring>
#include "SDKs/EATech/Apt/AptKeyMembersIndex.h"

// ===========================================================================
// gperf static data tables -- EXTRACTED from the decrypted X360 ARTIST.XEX
// .rdata (file_off = 0x3000 + vaddr - 0x82000000, big-endian):
//     asso_values[256] @ byte_82F723B0
//     lookup[35]       @ byte_82F78FB4   (signed; direct slot >=0, dup escape <0)
//     lengths[28]      @ byte_82F78F98   (per-slot expected keyword length)
//     wordlist[27]     @ off_82F78EC0    (Entry{ const char* name; int data })
// Every one of the 27 Key-object member names was verified to resolve back to
// its own slot through the reconstructed in_word_set below (and the dup-keyed
// pairs DOWN/HOME and PGDN/PGUP route correctly through the {base,count} table).
//
// The {base,count} descriptor that the negative lookup[] slots point at stores
// the run COUNT as a NEGATED value (the X360 computes the run-end pointer as
// `start - count*8`, i.e. count is subtracted -- see the asm `subf r6,r7,r11`).
// The dup walk below therefore negates lookup[offset + 1] to recover the
// real positive run length.
// ===========================================================================

// asso_values[256]: per-byte hash contribution. Default 35 (== TOTAL_KEYWORDS+...
// the gperf "not a key byte" sentinel: a non-key byte at a key position pushes
// the hash past MAX_HASH_VALUE). Only the bytes at the key positions of the
// keyword set carry real weights.

// lookup[35]: hash (0..MAX_HASH_VALUE) -> wordlist slot (>=0), or a negative
// duplicate-table escape. The dup descriptors are overlaid on the same array
// (slots 26/27 and 30/31 double as {base,count} pairs for the dup runs).

// lengths[28]: per-slot expected keyword length (slot order matches wordlist;
// the trailing 0 is the gperf sentinel). The dup path's interior pointer
// unk_82F78FB3 indexes into this same array.

// wordlist[27]: the Key-object member keywords and their per-member ids (the
// X360 .data payload consumed by AptKey::objectMemberLookup). Entry stride is
// 8 bytes (const char*; int), matching the X360 &wordlist[i] arithmetic.

// gperf perfect-hash lookup with duplicate-key resolution.
// Faithful reconstruction of the X360 pseudocode at 0x82AD5FB8. The control flow
// (length gate, length-gated 3-position hash, direct-vs-duplicate split, per-slot
// expected-length check, length-bounded byte compare) is preserved exactly; only
// register artifacts were lowered to named locals and the opaque .rdata tables to
// the static members declared in the header.
//
//   length gate : (len - 2) > 0x12        =>  reject   (2 <= len <= 20)
//   hash        : len
//                 + asso_values[str[7]]      (only when len > 7)
//                 + asso_values[str[5]]      (only when len > 5)
//                 + asso_values[str[1]]
//   hash gate   : hash > 0x22              =>  reject
//   lookup[hash]: >= 0  -> direct slot (length-checked, then byte-compare)
//                 <  0  -> duplicate range (walk a {base,count} run, byte-compare)
//
// Unlike the sibling text recognizers, the per-keyword compare here is
// LENGTH-BOUNDED (it walks exactly `len-1` trailing bytes; the asm's loop
// terminates on `ptr == str + len`, not on a NUL), so it is reconstructed as a
// bounded byte loop rather than a NUL-terminated strcmp.
const KeyMembersIndex::Entry*
KeyMembersIndex::in_word_set( const char* lpcStr, unsigned int luLen )
{
    static unsigned char asso_values[256] =
    {
        35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35,
        35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35,
        35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35,
        35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35,
        35,  0, 35, 25, 35,  5, 35, 15, 10,  5, 35, 20, 35, 35, 15,  0,
         0, 35, 35,  5,  0, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35,
        35,  5, 35,  0,  5,  0, 35, 20, 35,  0, 35, 35, 35, 35,  0,  0,
        35, 35,  0,  0, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35,
        35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35,
        35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35,
        35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35,
        35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35,
        35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35,
        35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35,
        35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35,
        35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35, 35
    };

    static signed char lookup[35] =
    {
          -1,   -1,    0,    1,  -58,    4,    5,    6,    7,    8,    9,   -1,
          10,   11,   12,   13,   14,   15,   16,  -54,   19,   20,   -1,   21,
          22,   23,  -10,   -2,   24,   25,  -25,   -2,   -1,   -1,   26
    };

    static unsigned char lengths[28] =
    {
        2, 3, 4, 4, 5, 6, 7, 8, 4, 5, 7, 13, 14, 5, 11, 7, 3, 4, 4, 5, 6, 18, 9, 20, 8, 9, 9, 0
    };

    static Entry wordlist[27] =
    {
        /*  0 */ { "UP",                  18  },
        /*  1 */ { "TAB",                 17  },
        /*  2 */ { "DOWN",                5   },
        /*  3 */ { "HOME",                9   },
        /*  4 */ { "SPACE",               16  },
        /*  5 */ { "isDown",              100 },
        /*  6 */ { "CONTROL",             3   },
        /*  7 */ { "getAscii",            107 },
        /*  8 */ { "LEFT",                11  },
        /*  9 */ { "RIGHT",               14  },
        /* 10 */ { "getCode",             102 },
        /* 11 */ { "getController",       103 },
        /* 12 */ { "removeListener",      105 },
        /* 13 */ { "SHIFT",               15  },
        /* 14 */ { "addListener",         104 },
        /* 15 */ { "ESCAPED",             8   },
        /* 16 */ { "END",                 6   },
        /* 17 */ { "PGDN",                12  },
        /* 18 */ { "PGUP",                13  },
        /* 19 */ { "ENTER",               7   },
        /* 20 */ { "INSERT",              10  },
        /* 21 */ { "getAnalogStickInfo",  106 },
        /* 22 */ { "DELETEKEY",           4   },
        /* 23 */ { "getAnalogTriggerInfo",108 },
        /* 24 */ { "CAPSLOCK",            2   },
        /* 25 */ { "isToggled",           101 },
        /* 26 */ { "BACKSPACE",           1   }
    };

    if ( luLen <= MAX_WORD_LENGTH && luLen >= MIN_WORD_LENGTH )
    {
        int hval = luLen;

        switch ( hval )
        {
            default:
            case 20:
            case 19:
            case 18:
            case 17:
            case 16:
            case 15:
            case 14:
            case 13:
            case 12:
            case 11:
            case 10:
            case 9:
            case 8:
                hval += asso_values[ (unsigned char)lpcStr[7] ];
            case 7:
            case 6:
                hval += asso_values[ (unsigned char)lpcStr[5] ];
            case 5:
            case 4:
            case 3:
            case 2:
                hval += asso_values[ (unsigned char)lpcStr[1] ];
                break;
        }

        if ( hval <= (int)MAX_HASH_VALUE && hval >= 0 )
        {
            int index = lookup[ hval ];

            if ( index >= 0 )
            {
                if ( luLen == lengths[ index ] )
                {
                    const char* s = wordlist[ index ].mpcName;

                    if ( *lpcStr == *s && !memcmp( lpcStr + 1, s + 1, luLen - 1 ) )
                        return &wordlist[ index ];
                }
            }
            else if ( index < -(int)DUP_CUTOFF )
            {
                // A run of words that share one hash value: its start, then its length negated.
                int offset = - 1 - (int)DUP_CUTOFF - index;
                const unsigned char* lengthptr = &lengths[ DUP_CUTOFF + lookup[ offset ] ];
                const Entry* wordptr = &wordlist[ (int)DUP_CUTOFF + lookup[ offset ] ];
                const Entry* wordendptr = wordptr + -lookup[ offset + 1 ];

                while ( wordptr < wordendptr )
                {
                    if ( luLen == *lengthptr )
                    {
                        const char* s = wordptr->mpcName;

                        if ( *lpcStr == *s && !memcmp( lpcStr + 1, s + 1, luLen - 1 ) )
                            return wordptr;
                    }
                    lengthptr++;
                    wordptr++;
                }
            }
        }
    }
    return 0;
}
