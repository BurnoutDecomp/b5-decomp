#include "GameSource/Gui/SatNav/BrnMapManager.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/texturestate.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/SatNav/BrnMapManager.cpp"
#include "SharedClasses/Gui/SatNav/BrnSatNavTile.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h" // CGS_ASSERT
#include "GameSource/Gui/BrnGuiCache.h"              // BrnGui::GuiCache (RecvEvent resource load)
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h" // CgsGui::sResourceTuple / ResourceRequestTypes
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h" // StateInterface::GetAllocator (Construct)
#include "SharedClasses/Gui/SatNav/BrnMapUtils.h"    // BrnGui::MapTransform (Construct's world box)

#include <cstdlib>   // qsort (RefreshActiveTextureArray)
#include <cstring>   // memset (Construct)
#include <cmath>     // fabsf (SetZoomLevel)

// BrnGui::MapManager - the sat-nav map tile manager bodies. The ctor value-initialises the
// leading sub-objects; RefreshActiveTextureArray rebuilds the flattened active-texture set;
// GetTileState / RemoveTileFromSet / SetZoomLevel manage the requested-tile cache. See the
// header for the (X360-pinned) member layout.
//
// ⭐ MOUNTABILITY (2026-08-29, main-menu wave D1). This TU used to hand-declare two MSVC CRT
// artifacts -- `_vector_constructor_iterator_` and rw::Resource::`default constructor closure'
// -- as extern "C" externals with no definition anywhere in the tree, which is why it could
// never be added to the build list. Both are gone: the ctor now spells the SAME construction
// as explicit C++ loops over the NAMED members (the committed-tree pattern for a PPC
// vector-ctor idiom). The rw::Resource closure @0x823FD950 is, verbatim,
//     li r11,0 ; stw r11,0(r3) ; stw r11,4(r3) ; stw r11,8(r3) ; stw r11,0xC(r3)
//     stw r11,0x10(r3) ; stw r11,0(r3) ; blr
// i.e. it ZEROES the whole 20-byte X360 rw::Resource -- exactly what value-initialising
// `rw::Resource()` does on the host (BaseResources<5>: five null base-resource pointers), so
// the semantics are preserved, not approximated.
//
// ⚠️ The old ctor also walked the object through RAW X360 BYTE OFFSETS (`new (lp + 0x2C8)`
// ...). Those offsets are 4-byte-pointer console offsets; on the LLP64 host sTileCache and
// sTexture are wider and every one of them pointed into the wrong member. Reaching the
// members BY NAME is both the campaign rule and the bug fix.

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/SatNav/BrnMapManager.cpp".

namespace BrnGui
{
    // ARTIST 0x82458590, DWARF cpp:60 (locals lmWorldSpace :83, lmNormalSpace :84, lvNTopLeft :87, lvNBottomRight :88, lvWTopLeft :90,
    // lvWBottomRight :91). The low-res backdrop covers the unit square, and that square taken into world space.
    void MapManager::Construct(CgsGui::StateInterface* lpStateInterface)
    {
        CGS_ASSERT_AT(lpStateInterface != NULL, "lpStateInterface != NULL", CGS_ARTIST_FILE, 62);   // cpp:62

        mpStateInterface = lpStateInterface;
        mpAllocator = lpStateInterface->GetAllocator();

        memset(mapDirectories, 0, sizeof(mapDirectories));
        memset(maRequestedTiles, 0, sizeof(maRequestedTiles));

        muTilesRequestedCount = 0;
        mbEnabled = false;
        meZoomLevel = E_ZOOM_MEDIUM;

        mLowResTextureCache.mpTile = NULL;
        mLowResTexture.mBB = SatNavTile::sRect(0.0f, 0.0f, 1.0f, 1.0f);
        mLowResTexture.mpTextureState = NULL;

        Matrix33 lmWorldSpace = MapTransform::GetWorldSpace();
        Matrix33 lmNormalSpace = MapTransform::GetNormalisedSpace();

        Vector2 lvNTopLeft(0.0f, 0.0f);
        Vector2 lvNBottomRight(1.0f, 1.0f);

        Vector2 lvWTopLeft = MapTransform::Transform(lvNTopLeft, lmNormalSpace, lmWorldSpace);
        Vector2 lvWBottomRight = MapTransform::Transform(lvNBottomRight, lmNormalSpace, lmWorldSpace);

        mLowResTexture.mBBWorld = SatNavTile::sRect(lvWTopLeft.X(), lvWTopLeft.Y(), lvWBottomRight.X(), lvWBottomRight.Y());
    }

    // DWARF cpp:270. ARTIST MainMapComponent::Update inlines it (0x824698D0).
    const MapManager::sActiveTextures* MapManager::GetActiveTextures() const
    {
        return &mActiveTextures;
    }

    // DWARF cpp:286. ARTIST MainMapComponent::Update inlines it (0x824698A0).
    bool MapManager::IsEnabled() const
    {
        return mbEnabled;
    }

    // DWARF cpp:319. ARTIST MainMapComponent::Update inlines it (0x82469884..0x8246989C).
    void MapManager::Update()
    {
        if (mbEnabled)
        {
            CalculateCurrentTileSet();
            RefreshActiveTextureArray();
        }
    }

    // DWARF cpp:538. ARTIST MainMapComponent::Update inlines it (0x82469864..0x82469880).
    void MapManager::SetWorldRect(Vector4::InParam lv4WorldRect)
    {
        mWorldRect.mfLeft = lv4WorldRect.X();
        mWorldRect.mfTop = lv4WorldRect.Y();
        mWorldRect.mfRight = lv4WorldRect.Z();
        mWorldRect.mfBottom = lv4WorldRect.W();
    }

    // @0x82448760 -- the bundle-load state of the requested-tile slot owning luID.
    SatNavTile::EBundleState MapManager::GetTileState(uint32_t luID) const
    {
        CGS_ASSERT_AT(luID != 0, "luID != 0", CGS_ARTIST_FILE, 746);

        uint32_t luIndex;   // DWARF cpp:748

        for (luIndex = 0; luIndex < KU_TILE_ARRAY_SIZE; ++luIndex)
        {
            const SatNavTile::sTileCache& lpRequestedTile = maRequestedTiles[luIndex];   // DWARF cpp:753
            if (lpRequestedTile.muID == luID)
            {
                return lpRequestedTile.meState;
            }
        }

        // No slot owns the id: the first free slot (no id, unloaded), else FULL.
        for (luIndex = 0; luIndex < KU_TILE_ARRAY_SIZE; ++luIndex)
        {
            const SatNavTile::sTileCache& lpRequestedTile = maRequestedTiles[luIndex];   // DWARF cpp:763
            if (lpRequestedTile.muID == 0 && lpRequestedTile.meState == SatNavTile::E_STATE_UNLOADED)
            {
                return lpRequestedTile.meState;
            }
        }
        return SatNavTile::E_STATE_FULL;
    }

    // TRIAL: header-inline getters (BrnSatNavTile.h:224 / :242 per ARTIST 0x82448648 / 0x824486A8).
    inline const SatNavTile::sRect& SatNavTile::GetBoundingBox(uint32_t luIndex) const
    {
        CGS_ASSERT_AT(luIndex < KU_MAX_NUMBER_OF_TEXTURES_PER_TILE, "luIndex < KU_MAX_NUMBER_OF_TEXTURES_PER_TILE",
                      "..\\..\\..\\SharedClasses\\Gui/SatNav/BrnSatNavTile.h", 224);
        return mBB[luIndex];
    }

    inline const SatNavTile::sRect& SatNavTile::GetWorldBoundingBox(uint32_t luIndex) const
    {
        CGS_ASSERT_AT(luIndex < KU_MAX_NUMBER_OF_TEXTURES_PER_TILE, "luIndex < KU_MAX_NUMBER_OF_TEXTURES_PER_TILE",
                      "..\\..\\..\\SharedClasses\\Gui/SatNav/BrnSatNavTile.h", 242);
        return mBBWorld[luIndex];
    }

    // @0x82448540 -- rebuild mActiveTextures from the low-res texture plus every LOADED
    // requested tile whose world bounding box overlaps the current world rect, then sort the
    // dynamic entries (everything after index 0) largest-world-area first.
    void MapManager::RefreshActiveTextureArray()
    {
        mActiveTextures.muTextureCount = 0;

        // The low-res backdrop texture, when present, is always active entry 0.
        if (mLowResTexture.mpTextureState != NULL)
        {
            mActiveTextures.maTextures[0] = mLowResTexture;
            mActiveTextures.muTextureCount = 1;
        }

        for (uint32_t luTileIndex = 0; luTileIndex < KU_TILE_ARRAY_SIZE; ++luTileIndex)
        {
            const SatNavTile::sTileCache& lTile = maRequestedTiles[luTileIndex];

            CGS_ASSERT_AT(mActiveTextures.muTextureCount < KU_MAX_TEXTURES_IN_CACHE,
                       "mActiveTextures.muTextureCount < KU_MAX_TEXTURES_IN_CACHE", CGS_ARTIST_FILE, 366);

            if (lTile.meState != SatNavTile::E_STATE_LOADED)
            {
                continue;
            }

            if (!lTile.mpTile->IsWithinWorldRect(mWorldRect))
            {
                continue;
            }

            for (uint32_t luIndex = 0; luIndex < lTile.mpTile->muTextureCount; ++luIndex)
            {
                mActiveTextures.maTextures[mActiveTextures.muTextureCount].mpTextureState = lTile.mapTextureStates[luIndex];
                mActiveTextures.maTextures[mActiveTextures.muTextureCount].mBB = lTile.mpTile->GetBoundingBox(luIndex);
                mActiveTextures.maTextures[mActiveTextures.muTextureCount].mBBWorld = lTile.mpTile->GetWorldBoundingBox(luIndex);

                ++mActiveTextures.muTextureCount;
            }
        }

        // Entry 0 (the low-res backdrop) stays pinned; sort the rest largest-area first.
        if (mActiveTextures.muTextureCount > 1)
        {
            qsort(&mActiveTextures.maTextures[1],
                  mActiveTextures.muTextureCount - 1,
                  sizeof(SatNavTile::sTexture),
                  SatNavTile::sTexture::QSortCallback);
        }
    }

    // @0x82448820 -- verify a tile is present and loaded before it is dropped from the set.
    // In this build the removal itself compiles away; only the two pre-conditions survive.
    // (GetTileState is evaluated as the asserted expression, matching the X360 unconditional call.)
    void MapManager::RemoveTileFromSet(SatNavTile* lpTile)
    {
        CGS_ASSERT_AT(lpTile != NULL,
            "lpTile != NULL", CGS_ARTIST_FILE, 979 /* ARTIST 0x8244884C */);

        CGS_ASSERT_AT(GetTileState(lpTile->muID) == SatNavTile::E_STATE_LOADED,
            "GetTileState( lpTile->muID) == SatNavTile::E_STATE_LOADED",
                CGS_ARTIST_FILE, 980 /* ARTIST 0x8244887C */);

    }

    namespace
    {
        // PPC fabs stand-in used by SetZoomLevel's area comparison.
        inline float MyAbs(float lfValue)
        {
            return ::fabsf(lfValue);
        }
    }

    // @0x8244F768 -- change the map zoom. When zooming out from HIGH to MEDIUM, any loaded
    // tile whose world area differs from the target zoom's reference tile area by more than
    // 1.5x the smaller of the two is pruned (it no longer matches the medium-zoom footprint).
    void MapManager::SetZoomLevel(EZoomLevel leZoomLevel)
    {
        const EZoomLevel leCurrentZoom = meZoomLevel;
        if (leCurrentZoom == leZoomLevel)
        {
            return;
        }

        if (leCurrentZoom == E_ZOOM_HIGH && leZoomLevel == E_ZOOM_MEDIUM)
        {
            const SatNavTileDirectory* lpDirectory = mapDirectories[E_ZOOM_HIGH];
            if (lpDirectory != NULL)
            {
                const SatNavTileDirectory::sTileItem& lReferenceItem = lpDirectory->mpaItems[0];
                const float lfReferenceArea =
                    MyAbs(lReferenceItem.mBB[0].mfBottom - lReferenceItem.mBB[0].mfTop) *
                    MyAbs(lReferenceItem.mBB[0].mfRight  - lReferenceItem.mBB[0].mfLeft);

                for (uint32_t luIndex = 0; luIndex < KU_TILE_ARRAY_SIZE; ++luIndex)
                {
                    const SatNavTile::sTileCache& lTile = maRequestedTiles[luIndex];
                    if (lTile.meState != SatNavTile::E_STATE_LOADED)
                    {
                        continue;
                    }

                    CGS_ASSERT_AT(lTile.mpTile != NULL,
                        "lTile.mpTile != NULL",
                        "..\\..\\..\\GameSource\\Gui/SatNav/BrnMapManager.cpp", 229);  // 0x8244F810

                    const SatNavTile::sRect& lWorldBB = lTile.mpTile->mBBWorld[0];
                    const float lfTileArea = MyAbs(
                        MyAbs(lWorldBB.mfBottom - lWorldBB.mfTop) *
                        MyAbs(lWorldBB.mfRight  - lWorldBB.mfLeft));

                    const float lfDifference = lfTileArea - lfReferenceArea;
                    const float lfSmallerArea = (lfDifference >= 0.0f) ? lfReferenceArea : lfTileArea;
                    if (MyAbs(lfDifference) > (lfSmallerArea * 1.5f))
                    {
                        RemoveTileFromSet(lTile.mpTile);
                    }
                }
            }
        }

        meZoomLevel = leZoomLevel;
    }

    // @0x8244F898 -- receive a GUI event. Only the cache-ready event (type 64) is handled: it
    // carries the resolved GuiCache pointer in its first word. The first time it arrives (before
    // the low-res backdrop texture exists) the manager loads the map's low-res texture resource,
    // builds a sampler texture-state for it through the resource allocator, and latches it as the
    // backdrop texture.
    void MapManager::RecvEvent(const CgsModule::Event* lpEvent, int32_t lEventType)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != NULL, " invalid event passed ", CGS_ARTIST_FILE, 408);

        const int32_t KI_GUI_CACHE_EVENT = 64;
        if (lEventType == KI_GUI_CACHE_EVENT)
        {
            // DWARF's locals (cpp:414..:416); the tuple is filled before the backdrop test
            // (ARTIST 0x8244F94C / 0x8244F954 store it ahead of the `bne`).
            const GuiEventCache* lpCacheEvent = static_cast<const GuiEventCache*>(lpEvent);
            GuiCache* lpGuiCache = lpCacheEvent->mpCachePointer;
            CgsGui::sResourceTuple lResourceTuple;

            // The low-res sat-nav map texture resource (id 199, a localised-text-class resource).
            lResourceTuple.muId   = 199u;
            lResourceTuple.meType = CgsGui::E_GUI_RESOURCETYPE_LOCALISED_TEXT;   // 11

            // Build the low-res backdrop texture-state exactly once.
            if (mLowResTexture.mpTextureState == NULL && lpGuiCache->EnsureResourceIsLoaded(lResourceTuple))
            {
                const void* lpTexture2D = lpGuiCache->GetLoadedResource(lResourceTuple.muId);
                CGS_ASSERT_AT(lpTexture2D != NULL, "lpTexture2D != NULL", CGS_ARTIST_FILE, 424);

                // Sampler parameters for the backdrop texture-state, through DWARF's setters in its
                // call order (cpp:426): clamp addressing, linear filtering.
                renderengine::TextureState::Parameters lTextureStateParams;
                lTextureStateParams.SetTexture(const_cast<renderengine::Texture*>(
                    static_cast<const renderengine::Texture*>(lpTexture2D)));
                lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
                lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
                lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
                lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);

                mLowResTextureCache.mTextureStateResources[0] = mpAllocator->Allocate(
                    renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
                mLowResTexture.mpTextureState = mLowResTextureCache.mapTextureStates[0] =
                    renderengine::TextureState::Initialize(mLowResTextureCache.mTextureStateResources[0],
                                                           lTextureStateParams);
            }
        }
    }

    // @0x8244FA80 -- rebuild the working tile set for the current world rect and zoom level. At
    // high zoom the sampled world rect is pulled inward by a quarter on every edge. Directory
    // tiles overlapping the (possibly inflated) rect would be added to the set; loaded tiles that
    // fell outside it would be dropped. In this build AddTileToSet / RemoveTileFromSet fold away,
    // leaving only their pre-condition asserts -- reproduced store-for-store against the asm.
    // Gated on the low-res backdrop texture being present (the map is only worked once loaded).
    void MapManager::CalculateCurrentTileSet()
    {
        const uint32_t luDirectoryIndex = static_cast<uint32_t>(meZoomLevel);

        if (mLowResTexture.mpTextureState == NULL)
        {
            return;
        }

        SatNavTile::sRect lWorldRect = mWorldRect;
        if (meZoomLevel == E_ZOOM_HIGH)
        {
            const float lfFactor = 0.25f;
            lWorldRect.mfLeft   = MyAbs(lWorldRect.mfLeft   * lfFactor) + lWorldRect.mfLeft;
            lWorldRect.mfTop    = MyAbs(lWorldRect.mfTop    * lfFactor) + lWorldRect.mfTop;
            lWorldRect.mfRight  = lWorldRect.mfRight  - (lWorldRect.mfRight  * lfFactor);
            lWorldRect.mfBottom = lWorldRect.mfBottom - (lWorldRect.mfBottom * lfFactor);
        }

        const SatNavTileDirectory* lpDirectory = mapDirectories[luDirectoryIndex];
        if (lpDirectory == NULL)
        {
            return;
        }

        // Directory tiles overlapping the world rect would be added (AddTileToSet inlined away).
        for (uint32_t luIndex = 0; luIndex < lpDirectory->muItemCount; ++luIndex)
        {
            const SatNavTileDirectory::sTileItem& lTileItem = lpDirectory->mpaItems[luIndex];
            if (lTileItem.IsWithinWorldRect(lWorldRect))
            {
                const char* lpcName = lTileItem.macBundleName;
                CGS_ASSERT_AT(lpcName != NULL, "lpcName != NULL", CGS_ARTIST_FILE, 671);
            }
        }

        // Loaded tiles that fell outside the world rect would be removed (RemoveTileFromSet inlined).
        for (uint32_t luIndex = 0; luIndex < KU_TILE_ARRAY_SIZE; ++luIndex)
        {
            const SatNavTile::sTileCache& lTile = maRequestedTiles[luIndex];
            if (lTile.meState != SatNavTile::E_STATE_LOADED)
            {
                continue;
            }
            if (lTile.mpTile->IsWithinWorldRect(lWorldRect))
            {
                continue;
            }

            // The inlined RemoveTileFromSet: both of its pre-condition asserts (lines 979 / 980) survive.
            RemoveTileFromSet(lTile.mpTile);
        }
    }
}
