// ============================================================================
// SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionTokeniser.cpp
//
// Lion token hashing and byte-order conversion.
// Reconstructed from the DecFIGS DWARF hints + the X360 asm (asm is authority for
// the per-type swap widths and the flag-token dedup logic). Members are
// accessed by name; the byte-swaps are DWARF's own per-arm lpBY blocks (see EndianTwiddle).
// ============================================================================

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionTokeniser.h"
#include "SDKs/Packages/Lion/Final/eauk_common/Common/ElfHash.h"
#include "SDKs/Packages/Lion/Final/eauk_common/Common/KeyTable.h"

// ----------------------------------------------------------------------------
// sLionMemberToken::EndianTwiddle  @ 0x82908B48
// DWARF LionTokeniser.cpp:1039 .. :1090 (PS3 0xD1F134): the swap width is selected by mType
// through the jump table (ARTIST 0x82908B78); every arm forms its own lpBY from lpStruct and
// mOffset (U8*, DWARF :1049 / :1062 / :1074 / :1087). The two block arms walk lOff / i
// (:1069 / :1070, :1082 / :1083). Arm order is the source order of ARTIST's layout.
// Casts: the swapped value is written back through a U16 / U32 store at lpBY (ARTIST 0x82908BC4
// `sth`, 0x82908BFC `stw`), DWARF types lpBY as U8*.
// ----------------------------------------------------------------------------
void sLionMemberToken::EndianTwiddle(void* apStruct) const
{
    if (apStruct != 0)
    {
        u8* lpStruct = static_cast<u8*>(apStruct);

        switch (mType)
        {
            // mType 3,4 -> one 16-bit value.
            case E_LION_MEMBER_U16:
            case E_LION_MEMBER_S16:
            {
                u8* lpBY = lpStruct + mOffset;
                // Cast: lpBY is U8* (DWARF :1049); the swapped half-word is stored back with ARTIST 0x82908BC4 `sth`.
                *reinterpret_cast<u16*>(lpBY) = static_cast<u16>((lpBY[0] << 8) | lpBY[1]);
                break;
            }

            // mType 5..11,14 -> one 32-bit value.
            case E_LION_MEMBER_U32:
            case E_LION_MEMBER_S32:
            case E_LION_MEMBER_F32:
            case E_LION_MEMBER_CALLBACK:
            case E_LION_MEMBER_FLAG:
            case E_LION_MEMBER_HASH:
            case E_LION_MEMBER_COLOUR:
            case E_LION_MEMBER_STRING:
            {
                u8* lpBY = lpStruct + mOffset;
                // Cast: lpBY is U8* (DWARF :1062); the swapped word is stored back with ARTIST 0x82908BFC `stw`.
                *reinterpret_cast<u32*>(lpBY) =
                    (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
                break;
            }

            // mType 13,15 -> 16-byte block (4 words).
            case E_LION_MEMBER_QUAT:
            case E_LION_MEMBER_VECTOR:
            {
                u32 lOff = mOffset;
                for (u32 i = 0; i < 4; ++i)
                {
                    u8* lpBY = lpStruct + lOff;
                    // The store forms its address from lOff again (ARTIST 0x82908C34 `stwx r9,r10,r4` on the first word,
                    // while the loads go through lpBY at 0x82908C04 .. 0x82908C1C); the matrix arm below stores through lpBY.
                    *reinterpret_cast<u32*>(lpStruct + lOff) =
                        (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
                    lOff += 4;
                }
                break;
            }

            // mType 12 -> 64-byte block (16 words).
            case E_LION_MEMBER_MATRIX:
            {
                u32 lOff = mOffset;
                for (u32 i = 0; i < 16; ++i)
                {
                    u8* lpBY = lpStruct + lOff;
                    // Cast: lpBY is U8* (DWARF :1087); the swapped word is stored back with ARTIST 0x82908D00 `stw`.
                    *reinterpret_cast<u32*>(lpBY) =
                        (((((static_cast<u32>(lpBY[0]) << 8) | lpBY[1]) << 8) | lpBY[2]) << 8) | lpBY[3];
                    lOff += 4;
                }
                break;
            }

            default:
                break;
        }
    }
}

// ----------------------------------------------------------------------------
// cLionTokenTable::EndianTwiddle  @ 0x82908E08
// Walk every token in the table and byte-swap the corresponding member of the
// struct image based at apStruct. A flag member (E_LION_MEMBER_FLAG)
// that re-appears at the same offset later in the table is twiddled only once
// (the first occurrence is skipped so the later duplicate performs the swap).
// ----------------------------------------------------------------------------
void cLionTokenTable::EndianTwiddle(void* apStruct) const
{
    if (!apStruct)
    {
        return;
    }

    for (const sLionMemberToken* lpToken = mpTokens; lpToken->mType != E_LION_MEMBER_NONE; ++lpToken)
    {
        if (lpToken->mType == E_LION_MEMBER_FLAG)
        {
            const sLionMemberToken* lpScan = lpToken + 1;
            u32 luDuplicate = 0;
            for (; lpScan->mType != E_LION_MEMBER_NONE; ++lpScan)
            {
                if (lpScan->mType == E_LION_MEMBER_FLAG && lpToken->mOffset == lpScan->mOffset)
                {
                    luDuplicate = 1;
                }
            }

            if (luDuplicate != 0)
            {
                continue;
            }
        }

        lpToken->EndianTwiddle(apStruct);
    }
}

// cLionTokenTable::BuildHashes @ 0x82908D98
void cLionTokenTable::BuildHashes()
{
    for (sLionMemberToken* lpToken = mpTokens; lpToken->mType != E_LION_MEMBER_NONE; ++lpToken)
    {
        if (lpToken->mpString)
            lpToken->mHash = ELFHASH::BuildHash(lpToken->mpString, 0);
        else
            lpToken->mHash = 0;
    }
}

// ----------------------------------------------------------------------------
// The member-type tables (DWARF LionTokeniser.cpp:24-69; external linkage). ARTIST .data:
//   gLionMemberTypeNameStrings sKeyString[16] @0x82F35D70   gLionMemberTypeNameTable {16, 0x82F35D70} @0x82F36A54
//   gLionMemberTypeSizes       sKeyValue[16]  @0x82F35E30   gLionMemberTypeSizeTable {16, 0x82F35E30} @0x82F36A4C
// A cKeyValueTable has nothing to hash, so only the name table has a start-up initialiser
// (0x82C70680, _cinit slot 0x82CD3100: `b cKeyStringTable::BuildHashes`).
// Each sKeyValue is {type tag, size in bytes}.
// ----------------------------------------------------------------------------
// LionTokeniser.cpp:24
sKeyString gLionMemberTypeNameStrings[16] =
{
    { 0, "none", 0 },
    { 1, "U8", 0 },
    { 2, "S8", 0 },
    { 3, "U16", 0 },
    { 4, "S16", 0 },
    { 5, "U32", 0 },
    { 6, "S32", 0 },
    { 7, "FP32", 0 },
    { 8, "CALLBACK", 0 },
    { 9, "FLAG", 0 },
    { 10, "HASH", 0 },
    { 11, "RGBA", 0 },
    { 14, "STRING", 0 },
    { 12, "MATRIX", 0 },
    { 13, "QUAT", 0 },
    { 15, "VECTOR", 0 },
};

// LionTokeniser.cpp:46
sKeyValue gLionMemberTypeSizes[16] =
{
    { 0, 0 },
    { 1, 1 },
    { 2, 1 },
    { 3, 2 },
    { 4, 2 },
    { 5, 4 },
    { 6, 4 },
    { 7, 4 },
    { 8, 4 },
    { 9, 4 },
    { 10, 4 },
    { 11, 4 },
    { 14, 4 },
    { 12, 64 },
    { 13, 16 },
    { 15, 16 },
};

// LionTokeniser.cpp:68
cKeyValueTable gLionMemberTypeSizeTable(gLionMemberTypeSizes, 16);

// LionTokeniser.cpp:69
cKeyStringTable gLionMemberTypeNameTable(gLionMemberTypeNameStrings, 16);
