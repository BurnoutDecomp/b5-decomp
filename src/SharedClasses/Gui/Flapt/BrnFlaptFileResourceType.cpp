#include "SharedClasses/Gui/Flapt/BrnFlaptFileResourceType.h"

#include "SharedClasses/Gui/Flapt/BrnFlaptFile.h"   // BrnFlapt::FlaptFile (FixUp/FixDown)
#include "GameShared/GameClasses/Core/CgsAssert.h"  // CGS_ASSERT
#include "rw/rwcore_structs.h"                       // rw::Resource, rw::BaseResourceDescriptors<5>

#include "types.hpp"   // uintptr_t

// The file name the original's assert strings carry (0x82059648).
#define CGS_ARTIST_BRNFLAPTFILERESOURCETYPE_FILE "..\\..\\..\\SharedClasses\\Gui/Flapt/BrnFlaptFileResourceType.cpp"

// BrnFlapt::FlaptFileResourceType member functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX:
//
//   GetTypeID                       @ 0x8246D7E8   -> 0x10020
//   GetSerialisedResourceDescriptor @ 0x8246FF98
//   GetImportCount                  @ 0x8246D7F8
//   GetImportPointer                @ 0x8246D858
//   FixDown                         @ 0x82471610   -> FlaptFile::FixDown
//   FixUp                           @ 0x82471618   -> FlaptFile::FixUp
//
// The x64 converter emits the native BrnFlapt::FlaptFile declaration, so these
// accessors use its named members. GetImportCount excludes the runtime-bound
// special tail; GetImportPointer retains ARTIST's total-texture defensive bound.

namespace BrnFlapt
{

// ---- GetTypeID @ 0x8246D7E8 ----------------------------------------------
static const uint32_t KU_FLAPT_FILE_RESOURCE_TYPE_ID = 0x10020;  // 65568

uint32_t FlaptFileResourceType::GetTypeID() const
{
    return KU_FLAPT_FILE_RESOURCE_TYPE_ID;
}

// ---- GetSerialisedResourceDescriptor @ 0x8246FF98 ------------------------
// The whole movie loads as one main block sized by the serialised header's size word (image+0x04),
// 16-byte aligned. DWARF BrnFlaptFileResourceType.cpp:57 / :61 names `lpFlaptFile` and the result
// `lDescriptor`: built with the (size, alignment) constructor, so a named local that keeps no entry-0 seed
// stores (ARTIST 0x8246FFF4..0x82470020 seeds entries 1..4 only). The assert's `> 0` test (`bgt` at
// 0x8246FFBC) and its second read of the size word at 0x8246FFE0 show the field is read directly both times;
// the assert is at :59 of the file named by the string at 0x82059648.
CgsResource::ResourceDescriptor
FlaptFileResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
{
    const FlaptFile* lpFlaptFile = static_cast<const FlaptFile*>(lpResource);

    CGS_ASSERT_AT(lpFlaptFile->muSizeInBytes > 0, "Uninitialised Flapt File resource",
                  CGS_ARTIST_BRNFLAPTFILERESOURCETYPE_FILE, 59);

    CgsResource::ResourceDescriptor lDescriptor(lpFlaptFile->muSizeInBytes, 16);
    return lDescriptor;
}

// ---- GetImportCount @ 0x8246D7F8 -----------------------------------------
// Number of imports = all texture slots minus the runtime-bound special tail.
uint32_t FlaptFileResourceType::GetImportCount(const void* lpResource) const
{
    const FlaptFile* lpFile = static_cast<const FlaptFile*>(lpResource);
    CGS_ASSERT(lpFile->muSizeInBytes != 0, "Uninitialised Flapt File resource");
    CGS_ASSERT(lpFile->muNumTextures >= lpFile->muNumSpecialTextures,
               "Invalid special-texture count in Flapt File");
    return lpFile->muNumTextures - lpFile->muNumSpecialTextures;
}

// ---- GetImportPointer @ 0x8246D858 ---------------------------------------
// Report import luIndex: its value is importTable[luIndex] (the serialised entry
// pointer), and its offset is that slot's byte position within the resource image.
void FlaptFileResourceType::GetImportPointer(const void* lpResource, uint32_t luIndex,
                                             uint32_t* lpuOffset, const void** lppValue) const
{
    const FlaptFile* lpFile = static_cast<const FlaptFile*>(lpResource);
    const uintptr_t lImage = reinterpret_cast<uintptr_t>(lpFile);
    CGS_ASSERT(lpFile->muSizeInBytes != 0, "Uninitialised Flapt File resource");
    CGS_ASSERT(luIndex < lpFile->muNumTextures,
        "Tried to acces out-of-range import on Flapt File");

    FlaptFile::GuiTexture** const lpImportTable = lpFile->mpapTextures;
    *lppValue  = lpImportTable[luIndex];
    *lpuOffset = static_cast<u32>(reinterpret_cast<uintptr_t>(&lpImportTable[luIndex]) - lImage);
}

// ---- FixDown @ 0x82471610 / FixUp @ 0x82471618 ---------------------------
// Thin wrappers: delegate the (un)relocation to the FlaptFile movie image itself.
void FlaptFileResourceType::FixDown(void* lpResource, const rw::Resource& lrResource) const
{
    static_cast<FlaptFile*>(lpResource)->FixDown(lrResource);
}

void FlaptFileResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
{
    static_cast<FlaptFile*>(lpResource)->FixUp(lrResource);
}

}
