#include "GameShared/GameClasses/Gui/View/CgsGuiFontCollection.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/View/CgsGuiFontCollection.cpp"
#include "GameShared/GameClasses/Fonts/CgsFont.h"                 // CgsResource::Font (typeface name field)
#include "GameShared/GameClasses/Core/CgsAssert.h"                // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"           // CgsCore::StrnCpy, CGSSTRNLOWER

#include <cstring>   // strstr

// =============================================================================
// CgsGui::FontCollection, BURNOUT_X360_ARTIST.XEX:
//   AddFont  0x82853030 (DWARF CgsGuiFontCollection.cpp:73)
//   FindFont 0x82853168 (DWARF CgsGuiFontCollection.cpp:98)
// The collection is an array of typed Font handles (CgsResource::SafeResourceHandle<Font>); an unused slot holds the
// null handle (CgsResource::NULLResourceHandle, 0x8305F174), which both functions compare against. FindFont matches
// the requested name against each registered font's typeface family name (the Font member at +0x150).
// =============================================================================

namespace CgsGui
{
    // DWARF CgsGuiFontCollection.cpp:26 / :29 / :34 / :40, all internal linkage (printed without extern). ARTIST
    // 0x820E08DC holds the two pairs: {0x820578F4, 0x820578F4} ("machinestd-bold" twice, one pooled literal) and
    // {0x820046A7 (""), 0x820E057C ("dfheic")}.
    const uint32_t KU_MAX_TYPEFACE_NAME_LENGTH = 128;

    struct FontMapping
    {
        const char* mpOriginal;
        const char* mpReplacement;
    };

    const FontMapping KA_FONT_MAP[2] =
    {
        { "machinestd-bold", "machinestd-bold" },
        { "",                "dfheic"          },
    };

    const int32_t KI_FONT_MAP_COUNT = 2;

    // DWARF CgsGuiFontCollection.cpp:73 (liTypeface :76; the slot test is SafeResourceHandle::operator== against the
    // null handle 0x8305F174, as Construct seeds the slots from; the failure stream :86 prints the typeface name through
    // SafeResourceHandle::operator->, ARTIST 0x828530F8, with the inline operator<<(const char*)'s <NULLSTRING> for null).
    void FontCollection::AddFont(const CgsResource::SafeResourceHandle<CgsResource::Font>& lTypeface)
    {
        for (int32_t liTypeface = 0; liTypeface < KI_MAX_NUM_TYPEFACES; ++liTypeface)
        {
            if (maTypefaces[liTypeface] == CgsResource::NULLResourceHandle)
            {
                maTypefaces[liTypeface] = lTypeface;
                return;
            }
        }

        CGS_FAIL_STREAM_AT("No room to add font " << lTypeface->macTypefaceFamilyName, CGS_ARTIST_FILE, 86);
    }

    // DWARF CgsGuiFontCollection.cpp:98: lacFontNameLower :104, liTypeface :108, liIndex :125; the calls are
    // CgsCore::StrnCpy (CgsStringUtils.h:55, whose streamed assert ARTIST inlines), SafeResourceHandle::operator!= /
    // operator-> and strstr. The name is lowercased and matched case-insensitively against the typeface names; a
    // KA_FONT_MAP row whose original name is in the request then retries with its replacement name.
    const CgsResource::SafeResourceHandle<CgsResource::Font>& FontCollection::FindFont(const char* lpcFontName) const
    {
        CGS_ASSERT_AT(lpcFontName != 0, "lpcFontName", CGS_ARTIST_FILE, 100);

        char lacFontNameLower[KU_MAX_TYPEFACE_NAME_LENGTH];
        CgsCore::StrnCpy(lacFontNameLower, lpcFontName, KU_MAX_TYPEFACE_NAME_LENGTH);
        CGSSTRNLOWER(lacFontNameLower, KU_MAX_TYPEFACE_NAME_LENGTH);

        int32_t liTypeface;
        for (liTypeface = 0; liTypeface < KI_MAX_NUM_TYPEFACES; ++liTypeface)
        {
            if (maTypefaces[liTypeface] != CgsResource::NULLResourceHandle)
            {
                if (std::strstr(lacFontNameLower, maTypefaces[liTypeface]->macTypefaceFamilyName))
                {
                    return maTypefaces[liTypeface];
                }
            }
        }

        for (int32_t liIndex = 0; liIndex < KI_FONT_MAP_COUNT; ++liIndex)
        {
            if (std::strstr(lacFontNameLower, KA_FONT_MAP[liIndex].mpOriginal))
            {
                for (liTypeface = 0; liTypeface < KI_MAX_NUM_TYPEFACES; ++liTypeface)
                {
                    if (maTypefaces[liTypeface] != CgsResource::NULLResourceHandle)
                    {
                        if (std::strstr(KA_FONT_MAP[liIndex].mpReplacement, maTypefaces[liTypeface]->macTypefaceFamilyName))
                        {
                            return maTypefaces[liTypeface];
                        }
                    }
                }
            }
        }

        CGS_ASSERT_STREAM_AT(maTypefaces[0] != CgsResource::NULLResourceHandle, "NO FONTS REGISTERED", CGS_ARTIST_FILE, 144);
        return maTypefaces[0];
    }
}

#undef CGS_ARTIST_FILE
