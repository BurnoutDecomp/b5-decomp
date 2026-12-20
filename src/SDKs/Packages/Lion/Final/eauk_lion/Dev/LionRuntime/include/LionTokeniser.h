#pragma once

// ============================================================================
// SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionTokeniser.h
//
// Lion (eauk_lion) text/data tokeniser member-token types.
//
// sLionMemberToken describes one field of a Lion struct: its value type
// (mType), an enum/value tag (mValue), the byte offset of the field within the
// owning struct (mOffset), the member's text name (mpString) and its hash
// (mHash). A null-mType token terminates a token array.
//
// cLionTokenTable wraps a pointer to a (null-terminated) sLionMemberToken array
// (mpTokens) and provides struct-wide operations over it.
//
// Layout/declarations are from the DecFIGS DWARF (LionTokeniser.h:38 / :138) and
// verified against the X360 asm. sLionMemberToken is 5 words (20 bytes) on X360:
//   mType@0  mValue@4  mOffset@8  mpString@12(ptr)  mHash@16
// EndianTwiddle steps the token array by sizeof(sLionMemberToken); members are
// accessed by name, never by raw offset.
//
// ============================================================================

#include "types.hpp"

// Lion member value-type tags (mType). DWARF has no enum for them. The names are the ones ARTIST's own table gives the
// values (gLionMemberTypeNameStrings 0x82F35D70, {tag, name}) and the sizes those of gLionMemberTypeSizes 0x82F35E30;
// only COLOUR differs from the table's spelling ("RGBA"). The tokens agree: 5 tags the U32 members
// (cParticleDescriptor::mLodGroup), 6 the S32 ones (cParticleMaterial::mFrameBase), 15 the cVector ones.
enum ELionMemberType
{
    E_LION_MEMBER_NONE     = 0,
    E_LION_MEMBER_U8       = 1,     // one byte: EndianTwiddle's jump table has no case for it
    E_LION_MEMBER_S8       = 2,
    E_LION_MEMBER_U16      = 3,
    E_LION_MEMBER_S16      = 4,
    E_LION_MEMBER_U32      = 5,
    E_LION_MEMBER_S32      = 6,
    E_LION_MEMBER_F32      = 7,
    E_LION_MEMBER_CALLBACK = 8,
    E_LION_MEMBER_FLAG     = 9,     // one bit (mValue) of the 32-bit flag word at mOffset
    E_LION_MEMBER_HASH     = 10,
    E_LION_MEMBER_COLOUR   = 11,
    E_LION_MEMBER_MATRIX   = 12,    // 64 bytes, 16 words
    E_LION_MEMBER_QUAT     = 13,    // 16 bytes, 4 words
    E_LION_MEMBER_STRING   = 14,
    E_LION_MEMBER_VECTOR   = 15,    // 16 bytes, 4 words
};

// LionTokeniser.h:38
struct sLionMemberToken
{
    // void EndianTwiddle(void* apStruct) const: byte-swap this member's value in
    // place within the struct image based at apStruct (apStruct + mOffset is the
    // field address). Width depends on mType.
    void EndianTwiddle(void* apStruct) const;

    u32   mType;
    u32   mValue;
    u32   mOffset;
    char* mpString;
    u32   mHash;
};

// LionTokeniser.h:138
struct cLionTokenTable
{
    // DWARF LionTokeniser.h:140 / :148. The constructor stores the array and hashes the member names; the
    // destructor is empty (ARTIST's atexit thunks for these tables are a bare `blr`, e.g. 0x82C75838). A
    // table defined at file scope is therefore {pointer in .data} plus a start-up initialiser that calls
    // BuildHashes and registers that thunk (0x82C70590: `bl cLionTokenTable::BuildHashes; bl atexit`).
    cLionTokenTable(sLionMemberToken* apTokens) : mpTokens(apTokens) { BuildHashes(); }
    ~cLionTokenTable() {}

    void BuildHashes();

    // void EndianTwiddle(void* apStruct) const: walk every token and byte-swap each
    // member of the struct image based at apStruct. Flag members (mType
    // E_LION_MEMBER_FLAG) that re-appear at the same offset later in the table are
    // twiddled only once.
    void EndianTwiddle(void* apStruct) const;

    sLionMemberToken* mpTokens;
};
