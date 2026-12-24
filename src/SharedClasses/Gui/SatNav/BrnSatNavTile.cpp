#include "SharedClasses/Gui/SatNav/BrnSatNavTile.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#define CGS_ARTIST_FILE_BRNSATNAVTILE_CPP "..\\..\\..\\SharedClasses\\Gui/SatNav/BrnSatNavTile.cpp"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnGui::SatNavTile::IsWithinWorldRect                    @0x82448068
//   BrnGui::SatNavTile::sRect::sRect                         @0x82447F50
//   BrnGui::SatNavTile::sTexture::QSortCallback              @0x82447F78
//   BrnGui::SatNavTileDirectory::sTileItem::IsWithinWorldRect@0x824480E0

#include <cmath>

namespace BrnGui
{
    // @0x82447F50 -- default rect is (left=0, top=0, right=1, bottom=1). Member init order
    // (left, top, right, bottom) matches the asm store order (flt 0.0 to +0/+4, 1.0 to +8/+0xC).
    SatNavTile::sRect::sRect()
        : mfLeft(0.0f)
        , mfTop(0.0f)
        , mfRight(1.0f)
        , mfBottom(1.0f)
    {
    }

    // DWARF BrnSatNavTile.cpp:77; ARTIST inlines it (MapManager::Construct 0x82458654..0x82458680).
    SatNavTile::sRect::sRect(float lfLeft, float lfTop, float lfRight, float lfBottom)
        : mfLeft(lfLeft)
        , mfTop(lfTop)
        , mfRight(lfRight)
        , mfBottom(lfBottom)
    {
    }

    // sRect::GetArea -- NO standalone X360 symbol; the compiler inlined it into its only caller,
    // QSortCallback @0x82447F78, where the two folded copies are visible verbatim
    // (0x82448008..0x82448050, sTexture::mBBWorld base +0x14):
    //     lfs   f13, 0x18(r30)   ; mfTop        lfs   f13, 0x14(r30)   ; mfLeft
    //     lfs   f0,  0x20(r30)   ; mfBottom     lfs   f12, 0x1C(r30)   ; mfRight
    //     fsubs f0,  f0,  f13    ; bottom-top   fsubs f13, f12, f13    ; right-left
    //     fabs  f0,  f0          fabs  f13, f13
    //     fmuls f0,  f0,  f13    ; |bottom-top| * |right-left|
    // which is exactly the formula BrnSatNavTile.h:53 already documents for this declaration.
    // Both operands are absolute-valued, so the rect need not be normalised.
    //
    // Landed 2026-08-26 (stuntrace waveB mount closure): this was the single unresolved external
    // standing between the exe and BrnMapManager.cpp, whose MapManager::MapManager() ctor the
    // grown BrnRaceMainHudState.h by-value members demand. See the mount request.
    float SatNavTile::sRect::GetArea() const
    {
        // ARTIST 0x82448008-0x82448050 uses fabs for each bounding-box dimension.
        return ::fabsf(mfBottom - mfTop) * ::fabsf(mfRight - mfLeft);
    }

    // @0x82447F78 -- qsort comparator: returns -1 only when A has smaller world area than B.
    int32_t SatNavTile::sTexture::QSortCallback(const void* lpA, const void* lpB)
    {
        CGS_ASSERT_AT((lpA != NULL) && (lpB != NULL), "(lpA != NULL) && (lpB != NULL)",
                      CGS_ARTIST_FILE_BRNSATNAVTILE_CPP, 117);

        const sTexture* lpTextureA = static_cast<const sTexture*>(lpA);
        const sTexture* lpTextureB = static_cast<const sTexture*>(lpB);

        CGS_ASSERT_AT(lpTextureA != NULL, "lpTextureA != NULL", CGS_ARTIST_FILE_BRNSATNAVTILE_CPP, 122);
        CGS_ASSERT_AT(lpTextureB != NULL, "lpTextureB != NULL", CGS_ARTIST_FILE_BRNSATNAVTILE_CPP, 123);

        const float lfAreaA = lpTextureA->mBBWorld.GetArea();
        const float lfAreaB = lpTextureB->mBBWorld.GetArea();

        return lfAreaA < lfAreaB ? -1 : 0;
    }

    // @0x82448068 -- true if any of this tile's world bounding boxes overlaps lRect.
    bool SatNavTile::IsWithinWorldRect(const sRect& lRect) const
    {
        for (uint32_t luIndex = 0; luIndex < muTextureCount; ++luIndex)
        {
            const sRect& lBB = mBBWorld[luIndex];
            if (lBB.mfLeft   <= lRect.mfRight  &&
                lBB.mfRight  >= lRect.mfLeft   &&
                lBB.mfTop    <= lRect.mfBottom &&
                lBB.mfBottom >= lRect.mfTop)
            {
                return true;
            }
        }

        return false;
    }

    // @0x824480E0 -- true if any of this directory item's bounding boxes overlaps lRect.
    bool SatNavTileDirectory::sTileItem::IsWithinWorldRect(const SatNavTile::sRect& lRect) const
    {
        for (uint32_t luIndex = 0; luIndex < muTextureCount; ++luIndex)
        {
            const SatNavTile::sRect& lBB = mBB[luIndex];
            if (lBB.mfLeft   <= lRect.mfRight  &&
                lBB.mfRight  >= lRect.mfLeft   &&
                lBB.mfTop    <= lRect.mfBottom &&
                lBB.mfBottom >= lRect.mfTop)
            {
                return true;
            }
        }

        return false;
    }

    // DWARF BrnSatNavTile.h:182 / :186, PS3 line table BrnSatNavTile.cpp:436 / :456: a pass over the item's textures with nothing to
    // convert (bdnz alone). ARTIST's callers keep only the load order it leaves (0x8245F4A8, 0x8245F4C0).
    void SatNavTileDirectory::sTileItem::FixUp(const rw::Resource& lBaseResource)
    {
        for (uint32_t luIndex = 0; luIndex < muTextureCount; ++luIndex)
        {
        }
    }

    void SatNavTileDirectory::sTileItem::FixDown(const rw::Resource& lBaseResource)
    {
        for (uint32_t luIndex = 0; luIndex < muTextureCount; ++luIndex)
        {
        }
    }
}

#undef CGS_ARTIST_FILE_BRNSATNAVTILE_CPP
