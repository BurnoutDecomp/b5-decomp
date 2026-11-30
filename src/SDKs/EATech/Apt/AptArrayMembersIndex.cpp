#include "SDKs/EATech/Apt/AptArrayMembersIndex.h"

#include <cstring>

// gperf perfect-hash lookup for ActionScript Array member names, reconstructed
// from the console's ArrayMembersIndex::in_word_set. Control flow is the
// console's exactly:
//
//   length gate : (len - 3) > 5               =>  reject   (3 <= len <= 8)
//   hash        : asso_values[str[len - 1]] + asso_values[str[0]] + len
//   hash gate   : hash > MAX_HASH_VALUE (27)  =>  reject
//   wordlist[hash] : first-char compare, then a strcmp of the tails
//
// Both tables are dumped from the console image .rdata. The asso_values table
// is a file-scope global (ArrayMembersIndex_asso_values), the wordlist a static
// local of in_word_set, the same placement gperf's C++ output uses.

// asso_values[256]: per-byte hash weight. 28 (MAX_HASH_VALUE + 1) is gperf's
// "not a key byte" value that pushes any foreign character past the hash gate;
// only the key-position bytes of the keyword set carry real weights:
//   'c'=5 'e'=15 'g'=0 'h'=10 'j'=5 'l'=0 'n'=0 'p'=0 'r'=5 's'=0 't'=0 'u'=0
static const unsigned char ArrayMembersIndex_asso_values[256] =
{
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28,  5, 28, 15, 28,  0, 10, 28,  5, 28,  0, 28,  0, 28,
     0, 28,  5,  0,  0,  0, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28
};

const ArrayMembersIndex::Entry*
ArrayMembersIndex::in_word_set(const char* lpcStr, unsigned int luLen)
{
    // wordlist[28], indexed directly by hash value. Keyword slots hold the
    // Array member name and its member id; empty slots hold {"", 0}, whose
    // leading NUL can never match a length-gated (len >= 3) input.
    static const Entry wordlist[WORDLIST_SLOTS] =
    {
        /* 0  */ { "",         0  },
        /* 1  */ { "",         0  },
        /* 2  */ { "",         0  },
        /* 3  */ { "pop",      AptArray_pop  },
        /* 4  */ { "sort",     AptArray_sort  },
        /* 5  */ { "shift",    AptArray_shift  },
        /* 6  */ { "sortOn",   AptArray_sortOn },
        /* 7  */ { "unshift",  AptArray_unshift  },
        /* 8  */ { "toString", AptArray_toString },
        /* 9  */ { "join",     AptArray_join  },
        /* 10 */ { "",         0  },
        /* 11 */ { "concat",   AptArray_concat  },
        /* 12 */ { "",         0  },
        /* 13 */ { "",         0  },
        /* 14 */ { "push",     AptArray_push  },
        /* 15 */ { "",         0  },
        /* 16 */ { "length",   AptArray_length  },
        /* 17 */ { "",         0  },
        /* 18 */ { "",         0  },
        /* 19 */ { "",         0  },
        /* 20 */ { "slice",    AptArray_slice },
        /* 21 */ { "splice",   AptArray_splice },
        /* 22 */ { "",         0  },
        /* 23 */ { "",         0  },
        /* 24 */ { "",         0  },
        /* 25 */ { "",         0  },
        /* 26 */ { "",         0  },
        /* 27 */ { "reverse",  AptArray_reverse  }
    };

    if (luLen >= MIN_WORD_LENGTH && luLen <= MAX_WORD_LENGTH)
    {
        const unsigned int key =
            ArrayMembersIndex_asso_values[static_cast<unsigned char>(lpcStr[luLen - 1])] +
            ArrayMembersIndex_asso_values[static_cast<unsigned char>(lpcStr[0])] + luLen;

        if (key <= MAX_HASH_VALUE)
        {
            const char* keyword = wordlist[key].mpcName;
            if (*lpcStr == *keyword && std::strcmp(lpcStr + 1, keyword + 1) == 0)
                return &wordlist[key];
        }
    }
    return 0;
}
