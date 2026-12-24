#include "GameShared/GameClasses/Fonts/Resources/CgsFontResourceType.h"
#include "GameShared/GameClasses/Fonts/CgsFont.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceTypeIds.h"
#include "rw/rwcore_structs.h"   // rw::Resource, rw::BaseResourceDescriptors<5>
#include "rw/core/base/rwptr/ptrnative.h"
#include <cstring>
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"   // NULLResourcePtr (0x82CD2C94, the unit's only start-up constant)

// CgsResource::FontResourceType -- the font handler (id 0x21). A faithful port of the X360 ARTIST
// bodies. The font's glyph table + atlas-page-pointer array are main-memory self-references
// rebased by FixUp/FixDown (ordinary serialised-pointer fixup); the atlas pages themselves are
// imported RwRasters reported through GetImportPointer (one per texture page).

namespace CgsResource
{
    void* FontResourceType::Serialise(const void* lpResource, const rw::Resource& lSerialisedResource,
                                      const ResourceDescriptor& lSerialisedResourceDescriptor) const
    {
        // DecFIGS CgsFontUnity.cpp:801-816 names the input/output pointers and the
        // 32-bit base. ARTIST 0x82835C84 and 0x82835CBC pass that base in r5.
        Font* lpFontIn = const_cast<Font*>(static_cast<const Font*>(lpResource));
        Font* lpFontOut = static_cast<Font*>(lSerialisedResource.GetMemoryResource());
        const u32 luSizeOfFont = lpFontIn->mSizeOfFont;
        // ARTIST 0x82835C84 passes the source address to the uint32_t overload.
        const u32 luFontInBaseValue = reinterpret_cast<u32>(lpFontIn);

        FixDown(lpFontIn, luFontInBaseValue);
        std::memcpy(lpFontOut, lpFontIn, luSizeOfFont);
        FixUp(lpFontOut, lSerialisedResource);
        FixUp(lpFontIn, luFontInBaseValue);
        return lSerialisedResource.GetMemoryResource();
    }

    uint32_t FontResourceType::GetTypeID() const
    {
        return E_RESOURCETYPE_FONT;  // 0x21 = 33 (X360 0x82834E50: "return 33")
    }

    ResourceDescriptor FontResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        // The X360 GetSerialisedResourceDescriptor (CgsFontResourceType.cpp:73) is folded in the
        // ARTIST image. The font records its own total allocation size (mSizeOfFont), and its
        // glyph table lives inside that one main block (the atlas pages are imports, not
        // sub-allocations), so the main slot is {mSizeOfFont, 16}. NOTE: build-time sizing -- the
        // load path uses each bundle entry's stored descriptor, not this.
        const Font* lpFont = static_cast<const Font*>(lpResource);
        ResourceDescriptor lDescriptor;
        u32* lpData = reinterpret_cast<u32*>(&lDescriptor);
        lpData[0] = lpFont->mSizeOfFont;  // slot0 (main) size
        lpData[1] = 16u;                  // slot0 align
        lpData[2] = 0u;  lpData[3] = 1u;
        lpData[4] = 0u;  lpData[5] = 1u;
        lpData[6] = 0u;  lpData[7] = 1u;
        lpData[8] = 0u;  lpData[9] = 1u;
        return lDescriptor;
    }

    void FontResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        // DecFIGS CgsFontUnity.cpp:779-787 declares this uint32_t base local.
        // ARTIST 0x82835CBC passes the base address in r5 to the u32 overload.
        const u32 luBaseValue = reinterpret_cast<u32>(lrResource.GetMemoryResource());
        FixUp(lpResource, luBaseValue);
    }

    // DecFIGS CgsFontResourceType.cpp:115. ARTIST 0x82835CBC passes the source base in r5.
    void FontResourceType::FixUp(void* lpResource, u32 luBaseValue) const
    {
        Font* lpFont = static_cast<Font*>(lpResource);
        const void* lpBase = reinterpret_cast<const void*>(luBaseValue);
        CGS_ASSERT_STREAM_AT(lpFont->muVersionId == Font::KU_FONT_VERSION_ID,
            "Mismatched font versions: expected v" << static_cast<u32>(Font::KU_FONT_VERSION_ID)
            << ", got v" << lpFont->muVersionId,
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\fonts\\Resources/CgsFontResourceType.cpp",
            124); // ARTIST 0x82835BB0 loads 0x820DE880.

        lpFont->mpTextureState = 0;
        lpFont->mpaFontCharIds = rw::RwPtrAddBasePtr(lpFont->mpaFontCharIds, lpBase);
        lpFont->mpaFontChars = rw::RwPtrAddBasePtr(lpFont->mpaFontChars, lpBase);
        lpFont->mpapTextures = rw::RwPtrAddBasePtr(lpFont->mpapTextures, lpBase);
        CGSSTRNLOWER(lpFont->macTypefaceFamilyName, Font::KI_TYPEFACE_MAX_CHARS);
    }

    void FontResourceType::FixDown(void* lpResource, const rw::Resource& lrResource) const
    {
        // DecFIGS CgsFontUnity.cpp:427-434 declares this uint32_t base local.
        // ARTIST 0x82835C84 passes the base address in r5 to the u32 overload.
        const u32 luBaseValue = reinterpret_cast<u32>(lrResource.GetMemoryResource());
        FixDown(lpResource, luBaseValue);
    }

    // DecFIGS CgsFontResourceType.cpp:189. ARTIST 0x82835C84 passes the source base in r5.
    void FontResourceType::FixDown(void* lpResource, u32 luBaseValue) const
    {
        Font* lpFont = static_cast<Font*>(lpResource);
        const void* lpBase = reinterpret_cast<const void*>(luBaseValue);

        u32 luIndex;
        // PS3 CgsFontResourceType.cpp:198 keeps a counted loop over the characters (+0x1C) with nothing left in it.
        for (luIndex = 0; luIndex < lpFont->muNumChars; ++luIndex)
        {
        }

        for (luIndex = 0; luIndex < lpFont->muNumTexturePages; ++luIndex)
        {
            lpFont->mpapTextures[luIndex] = rw::RwPtrSubtractBasePtr(lpFont->mpapTextures[luIndex], lpBase);
        }
        lpFont->mpaFontCharIds = rw::RwPtrSubtractBasePtr(lpFont->mpaFontCharIds, lpBase);
        lpFont->mpaFontChars = rw::RwPtrSubtractBasePtr(lpFont->mpaFontChars, lpBase);
        lpFont->mpapTextures = rw::RwPtrSubtractBasePtr(lpFont->mpapTextures, lpBase);
    }

    uint32_t FontResourceType::GetImportCount(const void* lpResource) const
    {
        // One import per atlas page (faithful to GetImportPointer / FixDown, which both iterate
        // muNumTexturePages). The X360 GetImportCount body (cpp:267) is folded.
        return static_cast<const Font*>(lpResource)->muNumTexturePages;
    }

    void FontResourceType::GetImportPointer(const void* lpResource, uint32_t luImportIndex,
                                            uint32_t* lpuOutOffset, const void** lppOutResource) const
    {
        const Font* lpFont = static_cast<const Font*>(lpResource);
        if (luImportIndex < lpFont->muNumTexturePages)
        {
            *lppOutResource = lpFont->mpapTextures[luImportIndex];
            // ARTIST 0x82834E7C-0x82834E88 subtracts the font base before adding the slot offset.
            *lpuOutOffset = reinterpret_cast<const u8*>(lpFont->mpapTextures)
                            - reinterpret_cast<const u8*>(lpFont)
                            + luImportIndex * sizeof(*lpFont->mpapTextures);
        }
        else
        {
            *lppOutResource = 0;
            *lpuOutOffset = 0;
        }
    }
}
