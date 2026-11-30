#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribdatabaseprivate.h"
// SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribarray.cpp
//
// Attrib::Array -- the variable-length attribute-array header. Reconstructed from
// BURNOUT_X360_ARTIST.XEX (AttribSys v1.2.1.2):
//   Destroy      @ 0x828093A0
//   GetData      @ 0x82804558
//   GetTypeDesc  @ 0x828078B8
//   ~Array       @ 0x82807948

#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribarray.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttribHashMapTablePolicy.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsys.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"

#define CGS_ARTIST_ATTRIBHASHMAP_FILE "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\attribsys/runtime/common/attribhashmap.h"

namespace Attrib
{

// Destroy @ 0x828093A0 -- run the (reference-type) element cleanup then return the whole
// Array block to the AttribSys package allocator, updating the shared byte census. The
// freed size is the header (8 bytes) plus the inline data region: the per-element bytes
// (muNumElementsHeader * elementSize, elementSize defaulting to a pointer's 4 when the
// array holds reference/pointer elements) plus the aligned data-region offset packed in
// muTypeInfo. Census update is unconditional; the allocator Free is guarded on a non-zero
// size -- i.e. HashMapTablePolicy::FreeWithCensusIf, here with the 'Attrib::Array' tag.
int Array::Destroy(Array* lpArray)
{
    u32 luElementSize = lpArray->muElementSize;
    if (luElementSize == 0)
        luElementSize = 4;

    const u32 luBlockSize =
        ((static_cast<u32>(lpArray->muTypeInfo) >> 12) & 0xFFFF8)
        + static_cast<u32>(lpArray->muNumElementsHeader) * luElementSize
        + 8;

    lpArray->~Array();

    return static_cast<int>(reinterpret_cast<intptr_t>(
        HashMapTablePolicy::FreeWithCensusIf(lpArray, luBlockSize, "Attrib::Array")));
}

// GetData @ 0x82804558 -- return a pointer to element luIndex's value. Out-of-range
// indices return null. For value arrays (muElementSize != 0) the element lives inline in
// the data region at this + dataOffset + 8 + elementSize*index. For reference/pointer
// arrays (muElementSize == 0) the data region is an array of 4-byte pointer slots at
// this + dataOffset + 8; the slot itself is dereferenced and its stored pointer returned.
void* Array::GetData(unsigned int luIndex) const
{
    if (luIndex < muNumElements)
    {
        const u32 luStride = muElementSize;
        const u8* lpBase = reinterpret_cast<const u8*>(this);
        if (luStride == 0)
        {
            const u32 luOffset = (static_cast<u32>(muTypeInfo) >> 12) & 0xFFFF8;
            return *reinterpret_cast<void* const*>(lpBase + luOffset + (luIndex + 2) * sizeof(void*));
        }

        const u32 luOffset = (static_cast<u32>(muTypeInfo) >> 12) & 0xFFFF8;
        return const_cast<u8*>(lpBase + (luOffset + luStride * luIndex) + sizeof(Array));
    }
    return 0;
}

// ARTIST resolves the packed type index through the database's checked vector.
// Array's destructor calls this member out of line at 0x82807964.
__declspec(noinline) const TypeDesc& Array::GetTypeDesc() const
{
    const u16 luTypeIndex = static_cast<u16>(muTypeInfo & 0x7FFFu);
    DatabasePrivate* lpPrivates = GetDatabasePrivate();

    u16 luIndex = luTypeIndex;
    if (luIndex >= lpPrivates->mNumCompiledTypes)
        luIndex = 0;
    return *lpPrivates->mCompiledTypes[luIndex];
}

// ~Array @ 0x82807948 -- destroy a (reference-type) Array's elements. Value arrays
// (muElementSize != 0) hold trivially-destructible inline data and need no teardown.
// Reference arrays (muElementSize == 0) store 4-byte pointers in the data region; each
// must be released through the schema type's handler. The handler is fetched via the
// TypeDesc (mHandler @ TypeDesc+0x14) and asserted present, then its Release virtual
// (ITypeHandler vtable slot 4, byte offset 0x10) is invoked once per element pointer.
Array::~Array()
{
    if (this->muElementSize != 0)
        return;

    ITypeHandler* lpHandler = GetTypeDesc().mHandler;
    // ARTIST 0x82807988..0x82807990: the assert sits in attribhashmap.h at line 214 (DWARF
    // attribhashmap.h:209 declares ~Array; its body is the header's).
    CGS_ASSERT_AT(lpHandler != NULL,
                  "Attrib::Array requires a type handler for reference types.",
                  CGS_ARTIST_ATTRIBHASHMAP_FILE, 214);

    u8* lpBase = reinterpret_cast<u8*>(this);
    void** lpElement =
        reinterpret_cast<void**>(lpBase + (((static_cast<u32>(this->muTypeInfo) >> 12) & 0xFFFF8) + 8));

    for (u32 luIndex = 0; luIndex < this->muNumElements; ++luIndex)
    {
        lpHandler->Release(*lpElement);
        ++lpElement;
    }
}

} // namespace Attrib
