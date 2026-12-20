#pragma once

// ============================================================================
// SDKs/Packages/Lion/Final/eauk_common/Common/KeyTable.h
//
// Lion's key tables (DecFIGS DWARF KeyTable.h:18-83). A sKeyValue pair maps one
// number to another, a sKeyString maps a key to a name and that name's hash.
// cKeyStringTable wraps a sKeyString array: the constructor stores {count, array}
// and hashes the names (BuildHashes, ARTIST 0x829081A8), so a table defined at file
// scope costs one `b cKeyStringTable::BuildHashes` start-up initialiser (the stores
// are static data, e.g. ARTIST .data 0x82F369AC = {33, 0x82F348D0}).
// The query methods are declared as in DWARF; this tree has no body for them (none is
// called by an ARTIST function that survived the link).
// ============================================================================

#include "types.hpp"

typedef u32 U32;

// KeyTable.h:18
struct sKeyValue
{
    U32 mKey;
    U32 mValue;
};

// KeyTable.h:24
struct sKeyString
{
    U32   mKey;
    char* mpString;
    U32   mHash;
};

// KeyTable.h:36
struct cKeyValueTable
{
public:
    cKeyValueTable(sKeyValue* apData, U32 aCount) : mCount(aCount), mpData(apData) {}

    U32  GetKey(U32) const;
    U32  GetValue(U32) const;
    bool IsKeyInTable(U32) const;
    bool IsValueInTable(U32) const;
    bool Validate() const;

private:
    U32        mCount;
    sKeyValue* mpData;
};

// KeyTable.h:61
struct cKeyStringTable
{
public:
    cKeyStringTable(sKeyString* apData, U32 aCount) : mCount(aCount), mpData(apData) { BuildHashes(); }

    U32   GetCount() const;
    U32   GetKeyFromIndex(U32);
    char* GetpStringFromIndex(U32);
    U32   GetKey(const char*) const;
    char* GetpString(U32) const;
    bool  IsKeyInTable(U32) const;
    bool  IsStringInTable(const char*) const;
    bool  Validate() const;
    void  BuildHashes();

private:
    U32         mCount;
    sKeyString* mpData;
};
