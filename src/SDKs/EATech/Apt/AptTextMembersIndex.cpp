#include <cstddef>
#include <cstring>
#include "SDKs/EATech/Apt/AptTextMembersIndex.h"

// gperf perfect-hash lookup for ActionScript TextField member names.
// Faithful reconstruction of the X360 pseudocode at 0x82AD6EB8. The control
// flow (length gate, length-gated 3-position hash, direct wordlist index,
// per-keyword strcmp) is preserved exactly; only register artifacts were
// lowered to named locals. Like the sibling TextFormatMembersIndex this gperf
// output has no key collisions, so the hash value indexes the wordlist
// directly -- there is no negative-index duplicate-table escape path.
//
//   length gate : (len - 4) > 0xD          =>  reject   (4 <= len <= 17)
//   hash        : len
//                 + asso_values[str[8]]      (only when len > 8)
//                 + asso_values[str[1]]      (str[1]; len >= 4 guarantees range)
//                 + asso_values[str[0]]
//   hash gate   : hash > 0x1D              =>  reject
//   wordlist[hash] : single keyword slot   =>  first-char + strcmp, return Entry*
//
// The two backing tables below were extracted from the X360 .rdata via the IDA
// database (tools/dump_text_tables.py):
//   asso_values[256] @ byte_82F72CB0
//   wordlist[30]     @ off_82F79AB0   (Entry{ const char* name; int data })
// Each keyword's hash was verified to land in exactly its extracted slot.

// asso_values[256]: per-byte hash contribution. Default 30 (== MAX_HASH_VALUE+1,
// the gperf "not a key byte" sentinel that pushes any non-keyword character
// past the hash gate). Only the bytes appearing at the key positions of the
// keyword set carry real weights (the 17 non-default entries, by ASCII index):
//   '_'(95)=5
//   'a'=0  'b'=0  'c'=15 'e'=0  'h'=0  'l'=5  'm'=0  'n'=5  'o'=0
//   'r'=15 's'=0  't'=0  'u'=10 'v'=5  'w'=15 'y'=25

// wordlist[30]: indexed directly by hash value. Real keyword slots hold the
// TextField member name and its member id (the X360 .data payload). Empty
// slots hold {"", 0}; their first char '\0' can never match a length-gated
// (len >= 4) input string, exactly as the gperf-emitted empty entries behave.

const TextMembersIndex::Entry*
TextMembersIndex::in_word_set( const char* lpcStr, unsigned int luLen )
{
    static unsigned char asso_values[256] =
    {
        30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30,
        30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30,
        30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30,
        30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30,
        30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30,
        30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30,  5,
        30,  0,  0, 15, 30,  0, 30, 30,  0, 30, 30, 30,  5,  0,  5,  0,
        30, 30, 15,  0,  0, 10,  5, 15, 30, 25, 30, 30, 30, 30, 30, 30,
        30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30,
        30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30,
        30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30,
        30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30,
        30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30,
        30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30,
        30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30,
        30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30
    };

    static Entry wordlist[WORDLIST_SLOTS] =
    {
        /* 0  */ { "",                  0  },
        /* 1  */ { "",                  0  },
        /* 2  */ { "",                  0  },
        /* 3  */ { "",                  0  },
        /* 4  */ { "text",              12 },
        /* 5  */ { "",                  0  },
        /* 6  */ { "border",            4  },
        /* 7  */ { "hscroll",           6  },
        /* 8  */ { "maxChars",          8  },
        /* 9  */ { "textWidth",         15 },
        /* 10 */ { "textHeight",        14 },
        /* 11 */ { "length",            7  },
        /* 12 */ { "_height",           19 },
        /* 13 */ { "variable",          17 },
        /* 14 */ { "maxscroll",         9  },
        /* 15 */ { "background",        2  },
        /* 16 */ { "borderColor",       5  },
        /* 17 */ { "mouseWheelEnabled", 21 },
        /* 18 */ { "autoSize",          1  },
        /* 19 */ { "multiline",         10 },
        /* 20 */ { "backgroundColor",   3  },
        /* 21 */ { "scroll",            11 },
        /* 22 */ { "",                  0  },
        /* 23 */ { "wordWrap",          18 },
        /* 24 */ { "textColor",         13 },
        /* 25 */ { "",                  0  },
        /* 26 */ { "_width",            20 },
        /* 27 */ { "",                  0  },
        /* 28 */ { "",                  0  },
        /* 29 */ { "type",              16 }
    };

    if ( luLen <= MAX_WORD_LENGTH && luLen >= MIN_WORD_LENGTH )
    {
        int hval = luLen;

        switch ( hval )
        {
            default:
            case 17:
            case 16:
            case 15:
            case 14:
            case 13:
            case 12:
            case 11:
            case 10:
            case 9:
                hval += asso_values[ (unsigned char)lpcStr[8] ];
            case 8:
            case 7:
            case 6:
            case 5:
            case 4:
            case 3:
            case 2:
                hval += asso_values[ (unsigned char)lpcStr[1] ];
            case 1:
                hval += asso_values[ (unsigned char)lpcStr[0] ];
                break;
        }

        if ( hval <= (int)MAX_HASH_VALUE && hval >= 0 )
        {
            const char* s = wordlist[ hval ].mpcName;

            if ( *lpcStr == *s && !strcmp( lpcStr + 1, s + 1 ) )
                return &wordlist[ hval ];
        }
    }
    return 0;
}
