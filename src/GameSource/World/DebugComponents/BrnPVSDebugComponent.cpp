#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS // ARTIST 0x822C9F68 references 0x8201AE48.
// Bodies for the streaming-PVS debug component, reconstructed from BURNOUT_X360_ARTIST.XEX:
//   PVSDebugComponent::Construct               @ 0x827B2108   (bodied here)
//   PVSDebugComponent::RenderHUD               @ 0x827CEAD8   (bodied here)
//   PVSDebugComponent::RenderCollisionZones    @ 0x827C7378   (bodied here)
//   PVSDebugComponent::OnActivate              @ 0x827B2178
//   PVSDebugComponent::RenderPVS               @ 0x827C6E58
//   PVSDebugComponent::RenderPvsCentrePosition @ 0x827BFB08
#include "GameSource/World/DebugComponents/BrnPVSDebugComponent.h"

#include "GameSource/Game/BrnGameModule.hpp"                                                   // BrnGameModule::sbShowStreamStallMessage
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h" // Debug2DImmediateRender (DrawCircle / DrawText / CalcTextWidth)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                                      // CgsCore::SPrintf
#include "GameSource/World/EntityModules/WorldEntityModule/BrnWorldEntityModule.h"
#include "GameSource/World/EntityModules/WorldEntityModule/PVSModule/BrnPVSModule.h"
#include "GameSource/Resource/SharedIO/BrnAssetIds.h"

#include "rw/math/vpu/vector2_operation.h"
#include "rw/math/vpu/vector3_operation.h"

namespace BrnWorld
{
    // ------------------------------------------------------------------------------------------
    // File-scope debug state. These are the X360 .bss/.data toggles this TU owns (a debug
    // component keeps its menu-bound flags as file-scope statics so the menu can point at a stable
    // address).
    //
    // ⭐ 2026-09-06 CONSTANT AUDIT: the collision-zone draw radius was 750.0 with the rationale
    // "the X360 .data initial 750.0 (mid-range of the registered 100..1500 SetRange)". The range
    // is right and 750 is indeed its midpoint -- but the midpoint of a range is not a datum. The
    // .data image word at flt_82F307F4 is 0x43480000 == 200.0, and that is the shipped default:
    // OnActivate registers the variable at 0x827B222C (`addi r30, r11, 0x7f4`, r11 = 0x82F30000)
    // then SetRange(100.0 flt_820049E0, 1500.0 flt_820266C4) / SetStep(20.0 flt_820CA5A8); the
    // draw reads the same word at 0x827C7474 (`lfs f0, 0x7f4(r22)`). 200 is inside the range, so
    // nothing ever contradicted 750 -- the overlay just drew a zone disc 3.75x too wide. Second
    // lying instrument in this file: KF_WORLD_TO_SCREEN_SCALE was 0.05 vs the image's 0.2 (a3f05287).
    // ------------------------------------------------------------------------------------------
    namespace
    {
        bool _mbShowPVS            = false;   // byte_8300E116 - "Show PVS"
        bool _mbShowCollisionZones = false;   // byte_8300E117 - "Show collision zones"
        s32  _miColourMode         = 0;       // dword_8300E11C - "Colours" (0 = by player-zone, 1 = by streaming status)
        f32  _mrDrawCollisionRadius = 200.0f; // flt_82F307F4 - "Draw collision zone radius"
    }

    // DWARF BrnPVSDebugComponent.cpp:35 and :55: both are BrnWorld names.
    // ARTIST RenderPVS indexes off_82F30CF4 directly. The raw table pins these eight strings,
    // including the empty second entry and the abbreviated PENDLOAD / ABORTING / PENDUNLOAD.
    static const char* kacStreamerStatusStrings[8] =
    {
        "UNKNOWN",
        "",
        "PENDLOAD",
        "LOADING",
        "READY",
        "ABORTING",
        "UNLOADING",
        "PENDUNLOAD",
    };

    const CgsDev::RGBA PVSDebugComponent::KU_SPHERE_COLOUR_PLAYER_ZONE     = rw::RGBA(255, 0, 0, 255);       // 0x82F30DF0
    const CgsDev::RGBA PVSDebugComponent::KU_SPHERE_COLOUR_NON_PLAYER_ZONE = rw::RGBA(255, 255, 0, 255);     // 0x82F30DF4
    const CgsDev::RGBA PVSDebugComponent::KU_PLAYER_POSITION_COLOUR        = rw::RGBA(255, 255, 255, 255);   // 0x82F30DF8

    CgsDev::RGBA kauZoneColours[8] =
    {
        rw::RGBA(255, 0, 0, 255),
        rw::RGBA(0, 255, 0, 255),
        rw::RGBA(0, 0, 255, 255),
        rw::RGBA(255, 0, 255, 255),
        rw::RGBA(255, 255, 0, 255),
        rw::RGBA(0, 255, 255, 255),
        rw::RGBA(255, 255, 255, 255),
        rw::RGBA(255, 136, 0, 255),
    };

    // @ 0x827B2108. Bind the world-entity module this component debugs and clear the collision-zone
    // table. The X360's leading bl is CgsDev::DebugComponent::Construct() (an empty COMDAT-folded
    // body @ 0x8284CB38, shared with BaseCollisionGenerator::Destruct - the decompiler attributes
    // the fold to the latter). The table walk zeroes all 256 records (a zeroed 16-byte sphere + a
    // zeroed zone-number word, 0x20 stride); the count, the can-render flag and the wireframe flag
    // are cleared. The `int result`/`return result` in the pseudocode is the register-passed `this`
    // artifact on a void function and is dropped.
    void PVSDebugComponent::Construct(WorldEntityModule* lpWorldEntityModule)
    {
        CgsDev::DebugComponent::Construct();   // ARTIST 0x827B2124 (folded at 0x8284CB38)

        mpWorldEntityModule = lpWorldEntityModule;

        mbCanRender        = false;   // +0x2030
        mbDrawPVSWireFrame = false;   // +0x2044

        for (s32 liIndex = 0; liIndex < KI_MAX_NUM_COLLISION_ZONES; ++liIndex)
        {
            maCollisionZones[liIndex].Construct();
        }

        miNumCollisionZones = 0;      // +0x2010
    }

    // @ 0x827B2178. Register the display modes and the live PVS/streaming
    // tunings used by the world update.
    void PVSDebugComponent::OnActivate()
    {
        _miColourMode = 1;
        maColourModeOptions[0].miValue = 1;
        maColourModeOptions[0].mpcName = "Streaming";
        // The embedded component's terminator is already zeroed by
        // BrnGameModule::DebugMemoryInit before placement construction.

        RegisterVariable(&_mbShowPVS, "Show PVS");
        RegisterVariable(&mbDrawPVSWireFrame, "Show PVS wire frame");
        RegisterVariable(&_miColourMode, "Colours");
        RegisterVariable(&_mbShowCollisionZones, "Show collision zones");
        SetOptions(&_miColourMode, maColourModeOptions);

        RegisterVariable(&_mrDrawCollisionRadius, "Draw collision zone radius");
        SetRange(&_mrDrawCollisionRadius, 100.0f, 1500.0f);
        SetStep(&_mrDrawCollisionRadius, 20.0f);

        RegisterVariable(&mpWorldEntityModule->mPVSModule.mbDebugRestrictZoneLists,
                         "Restrict PVS to 1 zone");

        RegisterVariable(&mfCentreZoneBaseScore, "Centre zone base score");
        SetRange(&mfCentreZoneBaseScore, 0.0f, 200.0f);
        SetStep(&mfCentreZoneBaseScore, 0.5f);

        RegisterVariable(&mfImmediateZoneBaseScore, "Immediate zone base score");
        SetRange(&mfImmediateZoneBaseScore, 0.0f, 200.0f);
        SetStep(&mfImmediateZoneBaseScore, 0.5f);

        RegisterVariable(&mfSecondaryZoneBaseScore, "Secondary zone base score");
        SetRange(&mfSecondaryZoneBaseScore, 0.0f, 200.0f);
        SetStep(&mfSecondaryZoneBaseScore, 0.5f);

        RegisterVariable(&mfDirectionalScoreMultiplier, "Score Multiplier");
        SetRange(&mfDirectionalScoreMultiplier, 0.0f, 10.0f);
        SetStep(&mfDirectionalScoreMultiplier, 0.1f);

        RegisterVariable(&_mbAllowStreamStalling, "Allow Stream Stalling");
        RegisterVariable(&BrnGame::BrnGameModule::sbShowStreamStallMessage, "Show stall message");
    }

    // @ 0x827CEAD8. The HUD pass: always draw the PVS overlay, then draw the collision-zone overlay
    // only while the "Show collision zones" toggle is set. (The toggle byte_8300E117 is the
    // file-scope _mbShowCollisionZones.) The pseudocode's `return RenderCollisionZones(...)` /
    // `return result` are void tail-call / this-artifacts and are dropped.
    void PVSDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpRender)
    {
        RenderPVS(lpRender);

        if (_mbShowCollisionZones)
        {
            RenderCollisionZones(lpRender);
        }
    }

    // @ 0x827C6E58. Project every loaded PVS polygon around the current PVS
    // centre, colour it either by response membership or streaming state, and
    // optionally draw the wire/label pass.
    const f32 PVSDebugComponent::KR_BOUNDING_SPHERE_TEXT_SIZE = 20.0f;   // 0x820CA5A8

    void PVSDebugComponent::RenderPVS(CgsDev::Debug2DImmediateRender* lpRenderer)
    {
        if (!mbCanRender)
            return;

        if (!_mbShowPVS)
            return;

        Vector2 lScreenSize = lpRenderer->GetVirtualScreenSize();
        char    lacBuffer[256];

        const PVSModule* lpPVSModule = &mpWorldEntityModule->mPVSModule;

        u32                          luNumZones = lpPVSModule->mZoneList->GetTotalZones();
        const CgsSceneManager::Zone* lpZones    = lpPVSModule->mZoneList->GetZones();

        u32 luIndex;
        s16 liPointIndex;

        Vector2 lPvsCentrePos;
        lPvsCentrePos.SetZero();
        lPvsCentrePos.SetX(mPvsCentrePosition.GetX());
        lPvsCentrePos.SetY(mPvsCentrePosition.GetZ());

        Vector2 lScreenCentre = lScreenSize * 0.5f;
        Vector2 laPointsToRender[32];

        static f32 lrScale = 0.2f;   // 0x82F30E2C

        for (luIndex = 0; luIndex < luNumZones; ++luIndex)
        {
            if (lpZones[luIndex].GetNumPoints() <= 32)
            {
                s32 liPVSZoneIndex = -1;

                Vector2 lMin;
                lMin.SetZero();
                lMin.SetX(100000000.0f);
                lMin.SetY(100000000.0f);

                for (liPointIndex = 0; liPointIndex < lpZones[luIndex].GetNumPoints(); ++liPointIndex)
                {
                    laPointsToRender[liPointIndex] = lpZones[luIndex].GetPoint(liPointIndex) - lPvsCentrePos;
                    laPointsToRender[liPointIndex] *= lrScale;
                    laPointsToRender[liPointIndex] += lScreenCentre;
                    lMin = rw::math::vpu::Min(lMin, laPointsToRender[liPointIndex]);

                    for (s32 liViewingPVSZone = 0; liViewingPVSZone < mpWorldEntityModule->mPlayerZoneResponse.GetZoneCount(); ++liViewingPVSZone)
                    {
                        if (lpZones[luIndex].GetId() == mpWorldEntityModule->mPlayerZoneResponse.GetZoneId(liViewingPVSZone))
                        {
                            liPVSZoneIndex = liViewingPVSZone;
                        }
                    }
                }

                CgsDev::RGBA lColour;

                InternalBaseStreamer::EAssetStatus leStatus =
                    mpWorldEntityModule->mWorldGraphicsStreamer.DebugGetAssetStatus(
                        BrnResource::MakeTrackUnitId(static_cast<u32>(lpZones[luIndex].GetId())));

                if (_miColourMode == 0)
                {
                    if (liPVSZoneIndex != -1)
                    {
                        if (liPVSZoneIndex == 0)
                            lColour = rw::RGBA(0, 255, 0, 20);
                        else
                            lColour = rw::RGBA(0, 0, 255, 20);

                        lpRenderer->DrawSolidConvexPolygon(laPointsToRender, lpZones[luIndex].GetNumPoints(), lColour);
                    }
                }
                else
                {
                    switch (leStatus)
                    {
                        case InternalBaseStreamer::E_AS_PENDING_LOAD:       lColour = rw::RGBA(255, 0, 0, 20); break;
                        case InternalBaseStreamer::E_AS_LOADING:            lColour = rw::RGBA(255, 255, 0, 20); break;
                        case InternalBaseStreamer::E_AS_READY:              lColour = rw::RGBA(0, 0, 255, 20); break;
                        case InternalBaseStreamer::E_AS_PENDING_ABORT_LOAD: lColour = rw::RGBA(255, 0, 255, 20); break;
                        case InternalBaseStreamer::E_AS_UNLOADING:          lColour = rw::RGBA(0, 0, 255, 20); break;
                        case InternalBaseStreamer::E_AS_PENDING_UNLOAD:     lColour = rw::RGBA(0, 255, 255, 20); break;
                        case InternalBaseStreamer::E_AS_UNKNOWN:
                        case InternalBaseStreamer::E_AS_NOT_IN_LIST:        lColour = rw::RGBA(0, 0, 0, 0); break;
                        default:                                            lColour = rw::RGBA(0, 0, 0, 0); break;
                    }

                    if (lColour.GetAlpha() != 0)
                    {
                        lpRenderer->DrawSolidConvexPolygon(laPointsToRender, lpZones[luIndex].GetNumPoints(), lColour);
                    }
                }

                if (mbDrawPVSWireFrame)
                {
                    lpRenderer->DrawWirePolygon(laPointsToRender, lpZones[luIndex].GetNumPoints(), rw::RGBA(255, 255, 255, 255));

                    if (lMin.X() >= 0.0f && lMin.X() <= 1000.0f && lMin.Y() >= 0.0f && lMin.Y() <= 1000.0f)
                    {
                        CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%d: %s", static_cast<s32>(lpZones[luIndex].GetId()), kacStreamerStatusStrings[leStatus]);
                        lpRenderer->DrawText(lacBuffer, lMin.X(), lMin.Y(), 15.0f, rw::RGBA(255, 255, 255, 255));
                    }
                }
            }
        }
    }

    // @ 0x827C7378. Draw every registered collision zone as a labelled bounding-sphere disc on the
    // top-down debug overlay, then draw the PVS-centre marker.
    //
    // The X360 hand-vectorises the per-zone math; reconstructed by behaviour here. For each of the
    // miNumCollisionZones records it:
    //   1. forms delta = zoneSphereCentre - mPvsCentrePosition and its length (the asm's
    //      vmsum3fp/vrsqrtefp Newton sequence == a length() of the 3D delta);
    //   2. culls the zone unless _mrDrawCollisionRadius > length (only zones within the draw radius
    //      of the PVS centre are shown - flt_82F307F4 is _mrDrawCollisionRadius);
    //   3. projects the zone centre to the overlay (worldXZ scaled by KF_WORLD_TO_SCREEN_SCALE,
    //      offset by the screenSize*0.5 overlay origin) and draws a KI_BOUNDING_SPHERE_SEGMENTS
    //      circle of screen radius = zoneRadius * KF_WORLD_TO_SCREEN_SCALE (the same scale),
    //      coloured by zoneNumber % 8 from the colour wheel;
    //   4. prints the zone number ("%d") and draws it centred on the disc (the X360 nudges the label
    //      left by half its CalcTextWidth and up by half KF_BOUNDING_SPHERE_TEXT_SIZE).
    // The X360 `MaybeDrawText(render, text, .., x, y, scale, .., colour, ..)` is
    // Debug2DImmediateRender::DrawText(text, x, y, scale, RGBA); the extra register args are
    // decompiler artifacts (confirmed against the sibling RoadRules/Trigger reconstructions).
    void PVSDebugComponent::RenderCollisionZones(CgsDev::Debug2DImmediateRender* lpRenderer)
    {
        // The conversions to f32 are read in place from the stack slot in ARTIST (from 0x827C760C): VecFloat::GetFloat.
        s32 liI;

        Vector2 lScreenSize   = lpRenderer->GetVirtualScreenSize();
        Vector2 lScreenCentre = lScreenSize * 0.5f;
        Vector2 lPvsCentrePos;
        lPvsCentrePos.SetZero();
        lPvsCentrePos.SetX(mPvsCentrePosition.GetX());
        lPvsCentrePos.SetY(mPvsCentrePosition.GetZ());

        static f32 lrScale = 0.2f;   // 0x82F30E30

        for (liI = 0; liI < miNumCollisionZones; ++liI)
        {
            CollisionZone* lpCollisionZone    = &maCollisionZones[liI];
            Vector3        lPlayerToSpherePos = lpCollisionZone->GetSpherePosition() - mPvsCentrePosition;

            // Only the zones inside the configured draw radius of the PVS centre.
            if (rw::math::vpu::Magnitude(lPlayerToSpherePos) < _mrDrawCollisionRadius)
            {
                // The zone centre (world XZ) on the overlay.
                Vector2      lSpherePos2D;
                f32          lrSphereRadius2D = lpCollisionZone->GetSphereRadius() * lrScale;
                CgsDev::RGBA lColour          = kauZoneColours[lpCollisionZone->GetZoneNumber() % 8];

                lSpherePos2D.SetX(lpCollisionZone->GetSpherePosition().GetX());
                lSpherePos2D.SetY(lpCollisionZone->GetSpherePosition().GetZ());
                lSpherePos2D = (lSpherePos2D - lPvsCentrePos) * lrScale + lScreenCentre;

                lpRenderer->DrawCircle(lSpherePos2D, lrSphereRadius2D, KI_BOUNDING_SPHERE_SEGMENTS, lColour);

                char lacTemp[8];
                CgsCore::SPrintf(lacTemp, sizeof(lacTemp), "%d", lpCollisionZone->GetZoneNumber());

                f32 lrTextWidth = lpRenderer->CalcTextWidth(lacTemp, KR_BOUNDING_SPHERE_TEXT_SIZE);
                lpRenderer->DrawText(lacTemp, (lSpherePos2D.X() - lrTextWidth * 0.5f).GetFloat(), (lSpherePos2D.Y() - 10.0f).GetFloat(), KR_BOUNDING_SPHERE_TEXT_SIZE, lColour);
            }
        }

        RenderPvsCentrePosition(lpRenderer);
    }

    // @ 0x827BFB08. The original marker is a 10-by-20 white rectangle centred
    // on the virtual screen.
    void PVSDebugComponent::RenderPvsCentrePosition(CgsDev::Debug2DImmediateRender* lpRenderer)
    {
        static const Vector2 lPlayerBoxHalfDims(5.0f, 10.0f);   // 0x8300FB20, guard bit 0x8300FB30

        Vector2 lScreenCentre = lpRenderer->GetVirtualScreenSize();
        lScreenCentre /= 2.0f;

        Vector2 lTopLeft;
        Vector2 lBottomRight;
        lTopLeft.SetX(lScreenCentre.X() - lPlayerBoxHalfDims.X());
        lTopLeft.SetY(lScreenCentre.Y() - lPlayerBoxHalfDims.Y());
        lBottomRight.SetX(lScreenCentre.X() + lPlayerBoxHalfDims.X());
        lBottomRight.SetY(lScreenCentre.Y() + lPlayerBoxHalfDims.Y());

        // ARTIST 0x827BFC68 uses the scalar two-corner wrapper.
        lpRenderer->DrawBox(lTopLeft.X(), lTopLeft.Y(), lBottomRight.X(), lBottomRight.Y(), KU_PLAYER_POSITION_COLOUR);
    }
}
