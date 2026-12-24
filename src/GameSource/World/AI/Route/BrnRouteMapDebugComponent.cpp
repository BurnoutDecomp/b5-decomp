
#define CGS_ARTIST_UNITY_BRNROUTEMAPDEBUGCOMPONENT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/Route/BrnRouteMapDebugComponent.cpp"
#include "GameSource/World/AI/Route/BrnRouteMapDebugComponent.h"
#include "GameShared/GameClasses/Containers/CgsArray.h"
#include "GameSource/Math/BrnMathUtils.h"
#include "GameSource/World/AI/BrnRouteRequestManager.h"
#include "GameSource/World/AI/BrnAIDebugUtils.h"
#include "GameSource/World/AI/BrnAIBoundaryLine.h"
#include "GameSource/World/AI/BrnAICar.h"
#include <cmath>

#include "GameSource/World/AI/Route/BrnRouteMapModule.h"                          // BrnAI::RouteMapModule
#include "GameSource/World/AI/Route/BrnRoute.h"                                   // BrnAI::Route
#include "GameSource/World/AI/BrnAIModule.h"                                      // BrnAI::AIModule (GetMasterRoute / GetDefaultDistanceFunctionName)
#include "SharedClasses/AI/AISectionsResourceType.h"                             // BrnAI::AISection / AISectionsData / Portal
#include "GameSource/World/AI/BrnAIPortal.h"                                      // BrnAI::Portal (GetPosition / GetLinkSectionIndex)
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h" // CgsDev::Debug2DImmediateRender
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h" // CgsDev::Debug3DImmediateRender
#include "GameShared/GameClasses/Development/CgsStrStream.h"                       // CgsDev::SimpleStrStream
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                                // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                           // CgsCore::SPrintf (DrawPortalIds)
#include "SharedClasses/StreetData/BrnStreetData.h"                               // BrnStreetData::KI_INVALID_SPAN_INDEX
#include "GameSource/World/AI/Route/BrnAStar.h"                                   // BrnAI::AStar / AStarNodePool (DrawAStarInMap)

#define CGS_ARTIST_AISECTIONSDATA_H_FILE "..\\..\\..\\SharedClasses\\AI/AISectionsData.h"
// BrnAI::RouteMapDebugComponent -- the AI route/section-map debug overlay. Reconstructed from the
// X360 ARTIST build (function addresses cited per method) cross-checked against the DecFIGS DWARF
// (member names/virtual shape) and the recovered dependency headers
// (AISection/AISectionsData/Portal/Route, the Debug2D/3D immediate renderers, SimpleStrStream).
//
// The X360 source path is "gamesource\unity\../World/AI/Route/BrnRouteMapDebugComponent.cpp"; the
// asserts in this file reproduce that exact path string + line numbers so the assert text matches
// the target.
//
// VMX NOTE: the X360 build vectorises the per-segment work in the draw loops (normalise a 2D
// direction, lerp two world points, transform a world (x,z) into map space). Those are reconstructed
// here as ordinary scalar/vector C++ -- the geometry, every branch, every cull and every draw call
// is preserved; the literal VMX register shuffles are not (they are pure compiler codegen).


namespace BrnAI
{

namespace
{
    // ARTIST table @0x82F30240 (.data), indexed in RenderHUD @0x82794110..118: DWARF :4 `const char *[5]`,
    // an array of non-const pointers that ARTIST reloads from .data.
    const char* KAPC_ASTAR_DISTANCE_FUNCTION_NAMES[5] = {
        "Euclidean", "EuclideanXBiased", "EuclideanYBiased", "Manhattan", "Diagonal"
    };

}
}

// The HUD draw loops' text calls go to Debug2DImmediateRender::DrawText(text, x, y, scale, colour),
// X360 0x82824048 (IDA's "MaybeDrawText").


namespace BrnAI
{
// ---- The class constants, DWARF BrnRouteMapDebugComponent.cpp:34..:55 -------------------------------
// The square is a .data word, 0x82F303FC == 62500.0f, which DrawPortalIds 0x82767F40, DrawPortals 0x82775280 and
// DrawAllPortalGeometry 0x827755C8 load; the RGBA words follow it from 0x82F30404.
// ARTIST's run 0x820C47DC..0x820C47EC, after the A* tables: 1.0, 1.5, 3.0, 250.0, 100.0.
const f32  RouteMapDebugComponent::KF_NODE_SIZE           = 1.0f;
const f32  RouteMapDebugComponent::KF_ROUTE_NODE_SIZE     = 1.5f;
const f32  RouteMapDebugComponent::KF_ASTAR_NODE_SIZE     = 3.0f;
const f32  RouteMapDebugComponent::KF_PORTAL_CULL_DIST    = 250.0f;
const f32  RouteMapDebugComponent::KF_PORTAL_CULL_DIST_SQ = KF_PORTAL_CULL_DIST * KF_PORTAL_CULL_DIST;
const f32  RouteMapDebugComponent::KF_HNG_CULL_DIST       = 100.0f;
const f32  RouteMapDebugComponent::KF_HNG_CULL_DIST_SQ    = KF_HNG_CULL_DIST * KF_HNG_CULL_DIST;   // 0x82F30400
const RGBA RouteMapDebugComponent::K_NORMAL_COLOUR(255, 255, 0, 255);       // 0x82F30404
const RGBA RouteMapDebugComponent::K_NODE_COLOUR(0, 255, 0, 255);           // 0x82F30408
const RGBA RouteMapDebugComponent::K_OPEN_NODE_COLOUR(255, 0, 255, 255);    // 0x82F3040C
const RGBA RouteMapDebugComponent::K_CLOSED_NODE_COLOUR(85, 0, 85, 255);    // 0x82F30410
const RGBA RouteMapDebugComponent::K_ROUTE_LINE_COLOUR(0, 0, 170, 255);     // 0x82F30414
const RGBA RouteMapDebugComponent::K_ROUTE_COLOUR(0, 0, 255, 255);          // 0x82F30418
const RGBA RouteMapDebugComponent::K_ROUTE_START_COLOUR(255, 0, 0, 255);    // 0x82F3041C
const RGBA RouteMapDebugComponent::K_ROUTE_END_COLOUR(255, 255, 255, 255);  // 0x82F30420
const RGBA RouteMapDebugComponent::K_AI_ROUTE_COLOUR(255, 0, 255, 255);     // 0x82F30424

// ====================================================================================================
// Construct  @0x82767E28
// ====================================================================================================
void RouteMapDebugComponent::Construct(RouteMapModule* lpRouteMapModule, AIModule* lpAIModule)
{
    // ARTIST's store order for the zero members (0x82767ED0..0x82767F20, the same as the PS3
    // body's), then the defaults and the colour-mode list element by element (the X360 schedules
    // their value stores first, the list's 0 last at 0x82767F20). The three map defaults are
    // plain literals: ARTIST reads 580.0 from a pooled literal beside this function's strings
    // (0x820C5708) and 450.0 from the shared literal 0x8203869C, so they were not named consts.
    CgsDev::DebugComponent::Construct();   // ARTIST 0x82767E40 (folded at 0x8284CB38)
    CGS_ASSERT_AT(lpRouteMapModule != NULL, "lpRouteMapModule != NULL", CGS_ARTIST_UNITY_BRNROUTEMAPDEBUGCOMPONENT_CPP_FILE, 88);

    mpRouteMapModule = lpRouteMapModule;           // +0x0C
    mpAIModule       = lpAIModule;                 // +0x14
    mpAISectionsData = NULL;                       // +0x10
    mbDrawAISectionMap             = false;        // +0x2C
    mbHighDetailMap                = false;        // +0x2D
    mbDrawDeadEndsInMap            = false;        // +0x33
    mbDrawCarsInMap                = false;        // +0x2E
    mbDrawCarRoutesInMap           = false;        // +0x2F
    mbDrawMasterRouteInMap         = false;        // +0x30
    mbCarInfoInMap                 = false;        // +0x32
    mbOnlyDrawOneCar               = false;        // +0x35
    mbDrawAStarInMap               = false;        // +0x31
    mbDrawEventBlockSectionsInMap  = false;        // +0x34
    miCarIndex                     = 0;            // +0x24
    miMapColourMode                = 0;            // +0x28
    mbDrawPortals                  = false;        // +0x37
    mbDrawPortalIds                = false;        // +0x38
    mbDrawPortalLines              = false;        // +0x39
    mbDrawHNGAsPlanes              = false;        // +0x3A
    mbOnlyDrawDataForPlayerSection = false;        // +0x36
    mbShowSectionInfo              = false;        // +0x3B
    miAISectionIndex               = 0;            // +0x3C
    mfMapScale   = 0.1f;                           // +0x18
    mfMapOffsetX = 580.0f;                         // +0x1C
    mfMapOffsetY = 450.0f;                         // +0x20
    maColourModeList[0].miValue = 0;               // +0x40
    maColourModeList[0].mpcName = "Plain";         // +0x44
    maColourModeList[1].miValue = 1;               // +0x48
    maColourModeList[1].mpcName = "Type";          // +0x4C
    maColourModeList[2].miValue = 2;               // +0x50
    maColourModeList[2].mpcName = "Speed";         // +0x54
}

// ARTIST inlined in RouteMapModule::Destruct @0x827750E8..0x82775124.
void RouteMapDebugComponent::Destruct()
{
    // ARTIST (inlined into RouteMapModule::Destruct, unity TU): li r5,0x8E at 0x82775100.
    CGS_ASSERT_AT(mpRouteMapModule != 0, "mpRouteMapModule != NULL", CGS_ARTIST_UNITY_BRNROUTEMAPDEBUGCOMPONENT_CPP_FILE, 142);
    mpRouteMapModule = 0;
    CgsDev::DebugComponent::Destruct();
}

// ====================================================================================================
// RenderWorld  @0x8278C7D0
// ----------------------------------------------------------------------------------------------------
// 3D overlays, each gated on its toggle: portals, portal-ids, portal-geometry, HNG-as-planes.
// ====================================================================================================
void RouteMapDebugComponent::RenderWorld(CgsDev::Debug3DImmediateRender* lpDisplay)
{
    CGS_ASSERT_AT(mpRouteMapModule != NULL,
        "mpRouteMapModule != NULL",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
            "../World/AI/Route/BrnRouteMapDebugComponent.cpp", 160 /* ARTIST 0x8278C800 */);


    if (mbDrawPortals)
        DrawPortals(lpDisplay);
    if (mbDrawPortalIds)
        DrawPortalIds(lpDisplay);
    if (mbDrawPortalLines)
        DrawAllPortalGeometry(lpDisplay);
    if (mbDrawHNGAsPlanes)
        DrawHNGAsPlanes(lpDisplay);
}

// ====================================================================================================
// RenderHUD  @0x827940A0
// ----------------------------------------------------------------------------------------------------
// The 2D minimap. Everything is gated behind mbDrawAISectionMap (the master toggle): if it is off,
// nothing in the HUD draws. The default-distance-function readout + master route are drawn when
// mbDrawMasterRouteInMap is set.
// ====================================================================================================
void RouteMapDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay)
{
    if (!mbDrawAISectionMap)
        return;

    DrawAISectionMap(lpDisplay);

    if (mbDrawCarsInMap)
        DrawCarsInMap(lpDisplay);

    if (mbDrawMasterRouteInMap)
    {
        // "Default distance function: <name>" -- the name table is indexed by the AI module's
        // current default distance-function enum. The label is rendered top-left, then the master
        // route itself uses the original packed value 0xFF0000FF (red with this renderer's packing).
        CgsDev::SimpleStrStream lStream;
        const char* lpcDistanceFunction = KAPC_ASTAR_DISTANCE_FUNCTION_NAMES[
            mpAIModule->mRouteRequestManager.meDefaultAStarDistanceFunction];
        lStream << "Default distance function: " << lpcDistanceFunction;
        lpDisplay->DrawText(lStream.GetBuffer(), 50.0f, 100.0f, 16.0f, rw::RGBA(255, 255, 255, 255));

        DrawRouteInMap(lpDisplay, mpAIModule->GetMasterRoute(), rw::RGBA(255, 0, 0, 255) /* -16776961 */);
    }

    if (mbDrawAStarInMap)
        DrawAStarInMap(lpDisplay);
    if (mbDrawEventBlockSectionsInMap)
        DrawEventBlockSectionsInMap(lpDisplay);
    if (mbDrawDeadEndsInMap)
        DrawDeadEndsInMap(lpDisplay);
    if (mbShowSectionInfo)
        DrawAISectionInfo(lpDisplay, static_cast<u16>(miAISectionIndex));
}

// ====================================================================================================
// GetName  @0x82767F30
// ====================================================================================================
const char* RouteMapDebugComponent::GetName() const
{
    return "Route Map";
}

// ARTIST vtable @0x820CDFC4, slot 4 ->0x82767678, ICF-folded with
// AIDebugComponent::GetPath. The three instructions return the literal "AI".
const char* RouteMapDebugComponent::GetPath() const
{
    return "AI";
}

// ====================================================================================================
// OnActivate  @0x8277FE50
// ----------------------------------------------------------------------------------------------------
// Register every toggle/slider/dropdown/action with the debug menu. The X360 resolves
// mpAISectionsData from the route-map module's memory resource first (so the section-index slider's
// max can be the live section count), then registers the variables in the asm's exact order.
// ====================================================================================================
void RouteMapDebugComponent::OnActivate()
{
    mpAISectionsData = mpRouteMapModule->GetAISectionsData();

    RegisterVariable(&mbDrawAISectionMap, "Draw AI section map");
    RegisterVariable(&mbHighDetailMap, "High detail map");

    RegisterVariable(&miMapColourMode, "Map colour mode");
    SetRange(&miMapColourMode, 0, 2);
    SetOptions(&miMapColourMode, maColourModeList);

    RegisterVariable(&mbDrawCarsInMap, "Draw cars in map");
    RegisterVariable(&mbDrawMasterRouteInMap, "Draw master route in map");
    RegisterVariable(&mbDrawCarRoutesInMap, "Draw car routes in map");
    RegisterVariable(&mbCarInfoInMap, "Draw car info in map");
    RegisterVariable(&mbDrawAStarInMap, "Draw A* in map");
    RegisterVariable(&mbDrawEventBlockSectionsInMap, "Draw event block sections");
    RegisterVariable(&mbDrawDeadEndsInMap, "Draw dead ends in map");
    RegisterVariable(&mbOnlyDrawOneCar, "Only draw one car");

    RegisterVariable(&miCarIndex, "Car Index");
    RegisterVariable(&mfMapScale, "Map scale");
    RegisterVariable(&mfMapOffsetX, "Map offset X");
    RegisterVariable(&mfMapOffsetY, "Map offset Y");
    SetRange(&miCarIndex, 0, 34);

    RegisterVariable(&mbDrawPortals, "Draw Portals");
    RegisterVariable(&mbDrawPortalIds, "Draw Portal IDs");
    RegisterVariable(&mbDrawPortalLines, "Draw Portal Geometry");
    RegisterVariable(&mbDrawHNGAsPlanes, "Draw HNG as planes");
    RegisterVariable(&mbOnlyDrawDataForPlayerSection, "Player section data only");

    SetRange(&mfMapScale, 0.05f, 1.0f);
    SetStep(&mfMapScale, 0.02f);
    SetStep(&mfMapOffsetX, 10.0f);
    SetStep(&mfMapOffsetY, 10.0f);

    RegisterVariable(&mbShowSectionInfo, "Show AI section info");
    RegisterVariable(&miAISectionIndex, "Section Index");
    RegisterFunction(&RouteMapDebugComponent::Advance100SectionsCallback, this, "+100 Sections");
    RegisterFunction(&RouteMapDebugComponent::Back100SectionsCallback, this, "-100 Sections");
    // X360: clrlwi r6, numSections, 16 -- the section-count max is taken as the low 16 bits.
    SetRange(&miAISectionIndex, 0, static_cast<s32>(mpAISectionsData->muNumSections & 0xFFFFu));
}

// ARTIST 0x8278C890; DWARF BrnRouteMapDebugComponent.cpp:336.
void RouteMapDebugComponent::DrawAISectionMap(CgsDev::Debug2DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpRouteMapModule != NULL, "mpRouteMapModule != NULL", CGS_ARTIST_UNITY_BRNROUTEMAPDEBUGCOMPONENT_CPP_FILE, 338);

    CgsDev::SimpleStrStream lStrStream;
    u16 luSectionIndex;
    s32 liLineCount = 0;

    for (luSectionIndex = 0; luSectionIndex < mpAISectionsData->muNumSections; ++luSectionIndex)
    {
        const AISection* lpAISection = mpAISectionsData->GetAISection(luSectionIndex);

        if ((liLineCount >= 2500) && !mbHighDetailMap)
        {
            break;
        }

        if (lpAISection->GetPortalCount() > 1)
        {
            f32 lfSectionLength = rw::math::vpu::Magnitude(lpAISection->GetPortal(1)->GetPosition()
                                                           - lpAISection->GetPortal(0)->GetPosition());

            if (mbHighDetailMap
                || ((lpAISection->GetSpanIndex() != BrnStreetData::KI_INVALID_SPAN_INDEX)
                    && !lpAISection->IsShortcut() && !lpAISection->IsAIShortcut()
                    && !lpAISection->IsInAir() && !lpAISection->IsInterstateExit()
                    && !(lfSectionLength <= 25.0f)))
            {
                if (lpAISection->GetPortalCount() == 2)
                {
                    Vector2 lPoint0 = ToMapCoords(lpAISection->GetPortal(0)->GetPosition());
                    Vector2 lPoint1 = ToMapCoords(lpAISection->GetPortal(1)->GetPosition());

                    // Join the next section's line on when the two meet at a portal.
                    if (luSectionIndex < mpAISectionsData->muNumSections - 1)
                    {
                        const AISection* lpNextSection = mpAISectionsData->GetAISection(luSectionIndex + 1);

                        if (lpNextSection->GetPortalCount() == 2)
                        {
                            Vector2 lPoint00 = ToMapCoords(lpAISection->GetPortal(0)->GetPosition());
                            Vector2 lPoint01 = ToMapCoords(lpAISection->GetPortal(1)->GetPosition());
                            Vector2 lPoint10 = ToMapCoords(lpNextSection->GetPortal(0)->GetPosition());
                            Vector2 lPoint11 = ToMapCoords(lpNextSection->GetPortal(1)->GetPosition());

                            // Four independent tests: each match advances the section index.
                            if (lPoint01 == lPoint10)
                            {
                                lPoint0 = lPoint00;
                                lPoint1 = lPoint11;
                                ++luSectionIndex;
                            }
                            if (lPoint00 == lPoint11)
                            {
                                lPoint0 = lPoint01;
                                lPoint1 = lPoint10;
                                ++luSectionIndex;
                            }
                            if (lPoint00 == lPoint10)
                            {
                                lPoint0 = lPoint01;
                                lPoint1 = lPoint11;
                                ++luSectionIndex;
                            }
                            if (lPoint01 == lPoint11)
                            {
                                lPoint0 = lPoint00;
                                lPoint1 = lPoint10;
                                ++luSectionIndex;
                            }
                        }
                    }

                    lpDisplay->DrawLine(lPoint0, lPoint1, GetSectionColour(miMapColourMode, lpAISection));
                    ++liLineCount;
                }
                else if (mbHighDetailMap)
                {
                    Vector2 lCentre = ToMapCoords(lpAISection->GetMiddle());
                    u32 luPortalIndex;

                    for (luPortalIndex = 0; luPortalIndex < lpAISection->GetPortalCount(); ++luPortalIndex)
                    {
                        const Portal* lpPortal = lpAISection->GetPortal(static_cast<u8>(luPortalIndex));

                        lpDisplay->DrawLine(lCentre, ToMapCoords(lpPortal->GetPosition()),
                                            GetSectionColour(miMapColourMode, lpAISection));
                        ++liLineCount;
                    }
                }
                else
                {
                    CGS_ASSERT_AT(lpAISection->GetPortalCount() <= 4, "lpAISection->GetPortalCount() <= 4",
                                  CGS_ARTIST_UNITY_BRNROUTEMAPDEBUGCOMPONENT_CPP_FILE, 440);

                    Vector2 laNonShortcutPoints[4];
                    s32 liNonPortalPointCount = 0;
                    u32 luPortalIndex;

                    for (luPortalIndex = 0; luPortalIndex < lpAISection->GetPortalCount(); ++luPortalIndex)
                    {
                        const Portal* lpPortal = lpAISection->GetPortal(static_cast<u8>(luPortalIndex));
                        const AISection* lpLinkAISection = mpAISectionsData->GetAISection(lpPortal->GetLinkSectionIndex());

                        if (!lpLinkAISection->IsShortcut())
                        {
                            laNonShortcutPoints[liNonPortalPointCount] = ToMapCoords(lpPortal->GetPosition());
                            ++liNonPortalPointCount;
                        }
                    }

                    if (liNonPortalPointCount >= 2)
                    {
                        lpDisplay->DrawLine(laNonShortcutPoints[0], laNonShortcutPoints[1],
                                            GetSectionColour(miMapColourMode, lpAISection));
                        ++liLineCount;
                    }
                }
            }
        }
    }

    lStrStream << "Section count: " << mpAISectionsData->GetAISectionCount() << ", Line count: " << liLineCount;
    lpDisplay->DrawText(lStrStream.GetBuffer(), 50.0f, 50.0f, 16.0f, rw::RGBA(255, 255, 255, 255));
}

// ARTIST export hole 0x8278D350, called directly from RenderHUD @0x827941B4.
// The target stream is decoded from the original image with tools/re/ppcdis.py;
// the X360 compares mx8Flags bits against DecFIGS' SHORTCUT (0x01) and NO_RESET
// (0x02) values, then highlights one-way portal links and duplicate destinations.
void RouteMapDebugComponent::DrawDeadEndsInMap(CgsDev::Debug2DImmediateRender* lpDisplay) const
{
    for (u32 luSectionIndex = 0; luSectionIndex < mpAISectionsData->GetAISectionCount(); ++luSectionIndex)
    {
        const AISection* lpAISection = mpAISectionsData->GetAISection(luSectionIndex);
        s32 liPortalIndex0;
        s32 liPortalIndex1;
        bool lbDrawSection = false;
        RGBA lColour(255, 255, 255, 255);

        // A section with a single way in and out.
        if (lpAISection->GetPortalCount() < 2)
        {
            if (lpAISection->IsNoReset())
            {
                lColour = rw::RGBA(0, 0, 255, 255);
            }
            else if (lpAISection->IsShortcut())
            {
                lColour = rw::RGBA(255, 0, 0, 255);
            }
            else
            {
                lColour = rw::RGBA(0, 255, 0, 255);
            }
            lbDrawSection = true;
        }

        // A section whose neighbour has no portal back.
        for (liPortalIndex0 = 0; liPortalIndex0 < lpAISection->GetPortalCount(); ++liPortalIndex0)
        {
            bool lbBackPortalFound = false;
            const AISection* lpLinkSectionIndex = mpAISectionsData->GetAISection(
                lpAISection->GetPortal(static_cast<u8>(liPortalIndex0))->GetLinkSectionIndex());

            for (liPortalIndex1 = 0; liPortalIndex1 < lpLinkSectionIndex->GetPortalCount(); ++liPortalIndex1)
            {
                if (lpLinkSectionIndex->GetPortal(static_cast<u8>(liPortalIndex1))->GetLinkSectionIndex() == luSectionIndex)
                {
                    lbBackPortalFound = true;
                }
            }

            if (!lbBackPortalFound)
            {
                lbDrawSection = true;
                lColour = rw::RGBA(0, 255, 255, 255);
            }
        }

        // Two portals into the same section.
        for (liPortalIndex0 = 0; liPortalIndex0 < lpAISection->GetPortalCount(); ++liPortalIndex0)
        {
            for (liPortalIndex1 = 0; liPortalIndex1 < lpAISection->GetPortalCount(); ++liPortalIndex1)
            {
                if (liPortalIndex0 != liPortalIndex1)
                {
                    if (lpAISection->GetPortal(static_cast<u8>(liPortalIndex0))->GetLinkSectionIndex()
                        == lpAISection->GetPortal(static_cast<u8>(liPortalIndex1))->GetLinkSectionIndex())
                    {
                        lbDrawSection = true;
                        lColour = rw::RGBA(255, 255, 255, 255);
                    }
                }
            }
        }

        if (lbDrawSection)
        {
            CgsDev::SimpleStrStream lStrStream;
            Vector2 lMapPos = ToMapCoords(lpAISection->GetMiddle());

            lStrStream << luSectionIndex << "-" << lpAISection->GetId();
            DrawX(lpDisplay, ToMapCoords(lpAISection->GetMiddle()), 5.0f, lColour);

            if (mbHighDetailMap)
            {
                lpDisplay->DrawText(lStrStream.GetBuffer(), lMapPos.GetX(), lMapPos.GetY(), 12.0f, rw::RGBA(255, 255, 255, 255));
            }
        }
    }
}

// ARTIST 0x8278D7B0; DWARF BrnRouteMapDebugComponent.cpp:582.
void RouteMapDebugComponent::DrawCarsInMap(CgsDev::Debug2DImmediateRender* lpDisplay) const
{
    for (s32 liAICarIndex = 0; liAICarIndex < KI_MAX_OUT_OF_RANGE_RACE_CARS; ++liAICarIndex)
    {
        const AICar* lpAICar = &mpAIModule->maAICars[liAICarIndex];

        if (mbOnlyDrawOneCar && (miCarIndex != liAICarIndex))
        {
            continue;
        }

        if (lpAICar->GetState() != E_AI_CAR_STATE_INACTIVE)
        {
            Vector2 lPos2D = ToMapCoords(lpAICar->GetPosition());
            Vector2 lDir2D = rw::math::vpu::Normalize(BrnMath::Flatten(lpAICar->GetDirection()));
            Vector2 lNormal2D(lDir2D.GetY(), -lDir2D.GetX());
            Vector2 laArrowPoints[4];
            RGBA lColour(0, 0, 0, 255);

            if (lpAICar->IsPlayerCar())
            {
                lColour = rw::RGBA(0, 128, 255, 200);
            }
            else if (lpAICar->GetState() == E_AI_CAR_STATE_OUT_OF_RANGE)
            {
                lColour = rw::RGBA(255, 0, 0, 200);
            }
            else if (lpAICar->GetState() == E_AI_CAR_STATE_IN_RANGE)
            {
                if (!lpAICar->IsCrashing())
                {
                    lColour = rw::RGBA(0, 255, 0, 200);
                }
                else
                {
                    lColour = rw::RGBA(32, 32, 32, 200);
                }
            }

            laArrowPoints[0] = lPos2D + lDir2D * 10.0f;
            laArrowPoints[1] = lPos2D - lDir2D * 4.0f - lNormal2D * 5.0f;
            laArrowPoints[2] = lPos2D;
            laArrowPoints[3] = lPos2D - lDir2D * 4.0f + lNormal2D * 5.0f;
            lpDisplay->DrawSolidConvexPolygon(laArrowPoints, 4, lColour);
            lpDisplay->DrawWirePolygon(laArrowPoints, 4, rw::RGBA(0, 0, 0, 255));

            if (mbCarInfoInMap)
            {
                CgsDev::SimpleStrStream lStrStream;

                lStrStream << static_cast<s32>(lpAICar->GetDistanceToCheckpoint()) << "m";
                lpDisplay->DrawText(lStrStream.GetBuffer(), lPos2D.GetX(), lPos2D.GetY() - 10.0f, 10.0f,
                                    rw::RGBA(255, 255, 255, 255));

                if (lpAICar->HasValidDestination())
                {
                    Vector3 lSectionPos = mpAISectionsData->GetAISection(lpAICar->GetDestinationSectionIndex())->GetMiddle();
                    Vector2 lSectionMapPos = ToMapCoords(lSectionPos);
                    lpDisplay->DrawLine(lPos2D, lSectionMapPos, rw::RGBA(255, 255, 255, 255));
                }
            }

            if (mbDrawCarRoutesInMap)
            {
                u16 luDestinationSectionIndex = lpAICar->GetDestinationSectionIndex();
                if (luDestinationSectionIndex != AICar::KI_INVALID_SECTION_INDEX)
                {
                    Vector3 lPos = mpAISectionsData->GetAISection(luDestinationSectionIndex)->GetMiddle();
                    lpDisplay->DrawCircle(ToMapCoords(lPos), 5.0f, 6, rw::RGBA(255, 255, 255, 255));
                }

                if (lpAICar->HasValidRoute())
                {
                    RGBA lColour = lpAICar->IsPlayerCar() ? rw::RGBA(255, 0, 128, 255) : K_AI_ROUTE_COLOUR;
                    DrawRouteInMap(lpDisplay, lpAICar->GetRoute(), lColour);
                }
            }
        }
    }
}

// ====================================================================================================
// DrawRouteInMap
// ----------------------------------------------------------------------------------------------------
// One minimap segment between each consecutive pair of route nodes.
// ====================================================================================================
void RouteMapDebugComponent::DrawRouteInMap(CgsDev::Debug2DImmediateRender* lpDisplay, const Route* lpRoute,
                                            RGBA lColour) const
{
    for (s32 liNodeIndex = 0; liNodeIndex < lpRoute->GetNodeCount() - 1; ++liNodeIndex)
    {
        Vector2 lPos2D = lpRoute->GetNode(liNodeIndex)->GetPosition();
        Vector2 lNextPos2D = lpRoute->GetNode(liNodeIndex + 1)->GetPosition();

        lpDisplay->DrawLine(ToMapCoords(lPos2D), ToMapCoords(lNextPos2D), lColour);
    }
}

// ARTIST 0x8278DD28; DWARF BrnRouteMapDebugComponent.cpp:713.
void RouteMapDebugComponent::DrawEventBlockSectionsInMap(CgsDev::Debug2DImmediateRender* lpDisplay) const
{
    for (s32 liCheckpointIndex = 0; liCheckpointIndex < 16; ++liCheckpointIndex)
    {
        CgsDev::SimpleStrStream lStrStream;
        s32 liBlockSectionIndex;
        // GetLength keeps the original unconstructed-array assert; the comparison after it is signed.
        s32 liBlockSectionCount = static_cast<s32>(mpAIModule->mRouteRequestManager.mauBlockSectionIds[liCheckpointIndex].GetLength());

        if (liBlockSectionCount > 0)
        {
            lStrStream << "Checkpoint " << liCheckpointIndex << ", Block section count: " << liBlockSectionCount << " ( ";

            for (liBlockSectionIndex = 0; liBlockSectionIndex < liBlockSectionCount; ++liBlockSectionIndex)
            {
                s32 liAISectionIndex;
                u32 lAISectionId = mpAIModule->mRouteRequestManager.mauBlockSectionIds[liCheckpointIndex][liBlockSectionIndex];

                lStrStream << lAISectionId << " ";

                for (liAISectionIndex = 0; liAISectionIndex < mpAISectionsData->GetAISectionCount(); ++liAISectionIndex)
                {
                    const AISection* lpAISection = mpAISectionsData->GetAISection(liAISectionIndex);
                    if (lpAISection->GetId() == lAISectionId)
                    {
                        Vector2 lMapPos = ToMapCoords(mpAISectionsData->GetAISection(liAISectionIndex)->GetMiddle());
                        DrawX(lpDisplay, lMapPos, 5.0f, rw::RGBA(255, 0, 0, 255));
                        break;
                    }
                }
            }

            lStrStream << " )";
            lpDisplay->DrawText(lStrStream.GetBuffer(), 50.0f, 100.0f + (liCheckpointIndex * 20.0f), 16.0f,
                                rw::RGBA(255, 255, 255, 255));
        }
    }
}

// ====================================================================================================
// DrawAStarInMap
// ----------------------------------------------------------------------------------------------------
// The route-map module's A* search state: every live node as a point (green while open), a text line
// with the open count, the per-bucket and total closed counts, the cost weight, iteration count,
// distance heuristic and the block-section ids, and an X over each block section.
// The heuristic test checks Euclidean on its own before the else-if chain over the others, so a
// Euclidean search prints "EuclideanUnknown".
// ====================================================================================================
void RouteMapDebugComponent::DrawAStarInMap(CgsDev::Debug2DImmediateRender* lpDisplay) const
{
    s32 liBlockSectionIndex;
    s32 liNodeIndex;
    s32 liPartitionIndex;
    s32 liClosedNodeCount = 0;
    AStarNodePool* lpAStarNodePool = &mpRouteMapModule->mAStar.mAStarNodePool;
    CgsDev::SimpleStrStream lStrStream;

    lStrStream << "Open nodes: " << lpAStarNodePool->muOpenNodeCount;
    lStrStream << ", Closed nodes: ( ";

    for (liPartitionIndex = 0; liPartitionIndex < AStarNodePool::KU_PARTITION_COUNT; ++liPartitionIndex)
    {
        liClosedNodeCount += lpAStarNodePool->mauNodeCount[liPartitionIndex];
        lStrStream << lpAStarNodePool->mauNodeCount[liPartitionIndex] << " ";

        for (liNodeIndex = 0; liNodeIndex < lpAStarNodePool->mauNodeCount[liPartitionIndex]; ++liNodeIndex)
        {
            s32 liGlobalIndex = liPartitionIndex * AStarNodePool::KU_MAX_PARTITION_NODES + liNodeIndex;
            AStarNode* lpNode = lpAStarNodePool->GetNode(static_cast<u16>(liGlobalIndex));
            RGBA lColour;
            Vector2 lPos2D = ToMapCoords(Vector2(lpNode->GetPosition().X(), lpNode->GetPosition().Y()));

            if (lpNode->IsOpen())
            {
                lColour = rw::RGBA(0, 255, 0, 255);
            }
            else
            {
                lColour = rw::RGBA(200, 0, 0, 255);
            }

            DrawPoint(lpDisplay, lPos2D, 2.0f, lColour);
        }
    }

    lStrStream << ")" << liClosedNodeCount;
    lStrStream << ", Cost weight: " << mpRouteMapModule->mAStar.mfCostWeight;
    lStrStream << ", Iteration count: " << mpRouteMapModule->mAStar.miIterationCount;
    lStrStream << ", Distance function: ";

    if (mpRouteMapModule->mAStar.mpDistanceFunction == &AStar::EuclideanDistance)
    {
        lStrStream << "Euclidean";
    }

    // Not chained to the test above, so a Euclidean search prints "EuclideanUnknown".
    if (mpRouteMapModule->mAStar.mpDistanceFunction == &AStar::EuclideanDistanceXBiased)
    {
        lStrStream << "EuclideanXBiased";
    }
    else if (mpRouteMapModule->mAStar.mpDistanceFunction == &AStar::EuclideanDistanceYBiased)
    {
        lStrStream << "EuclideanYBiased";
    }
    else if (mpRouteMapModule->mAStar.mpDistanceFunction == &AStar::DiagonalDistance)
    {
        lStrStream << "Diagonal";
    }
    else
    {
        lStrStream << "Unknown";
    }

    lStrStream << ", Block sections : " << mpRouteMapModule->mAStar.miBlockSectionCount << " (";

    for (liBlockSectionIndex = 0; liBlockSectionIndex < mpRouteMapModule->mAStar.miBlockSectionCount; ++liBlockSectionIndex)
    {
        s32 liAISectionIndex;
        u32 lAISectionId = mpRouteMapModule->mAStar.maBlockSectionIds[liBlockSectionIndex];

        lStrStream << lAISectionId << " ";

        for (liAISectionIndex = 0; liAISectionIndex < mpAISectionsData->GetAISectionCount(); ++liAISectionIndex)
        {
            const AISection* lpAISection = mpAISectionsData->GetAISection(liAISectionIndex);
            if (lpAISection->GetId() == lAISectionId)
            {
                Vector2 lMapPos = ToMapCoords(mpAISectionsData->GetAISection(liAISectionIndex)->GetMiddle());
                lpDisplay->DrawLine(lMapPos + Vector2(-5.0f, -5.0f), lMapPos + Vector2(5.0f, 5.0f), rw::RGBA(255, 0, 0, 255));
                lpDisplay->DrawLine(lMapPos + Vector2(-5.0f, 5.0f), lMapPos + Vector2(5.0f, -5.0f), rw::RGBA(255, 0, 0, 255));
                break;
            }
        }
    }

    lStrStream << ")";
    lpDisplay->DrawText(lStrStream.GetBuffer(), 50.0f, 70.0f, 16.0f, rw::RGBA(255, 255, 255, 255));
}

// ARTIST 0x82775280; DWARF BrnRouteMapDebugComponent.cpp:869.
void RouteMapDebugComponent::DrawPortals(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpRouteMapModule != NULL, "mpRouteMapModule != NULL", CGS_ARTIST_UNITY_BRNROUTEMAPDEBUGCOMPONENT_CPP_FILE, 871);

    u16 luSectionIndex;
    Vector3 lCameraPos = lpDisplay->GetCameraPosition();
    Vector3 lDist;

    for (luSectionIndex = 0; luSectionIndex < mpAISectionsData->muNumSections; ++luSectionIndex)
    {
        const AISection* lpAISection = mpAISectionsData->GetAISection(luSectionIndex);
        u8 lu8NumPortals = lpAISection->GetPortalCount();
        u8 lu8PortalIndex;

        if (lu8NumPortals == 0)
        {
            continue;
        }

        lDist = lpAISection->GetPortal(0)->GetPosition() - lCameraPos;
        if (rw::math::vpu::MagnitudeSquared(lDist) > KF_PORTAL_CULL_DIST_SQ)
        {
            continue;
        }

        for (lu8PortalIndex = 0; lu8PortalIndex < lu8NumPortals; ++lu8PortalIndex)
        {
            const Portal* lpPortal = lpAISection->GetPortal(lu8PortalIndex);
            Vector3 lPosition = lpPortal->GetPosition();
            Vector3 lOffset(KF_NODE_SIZE, KF_NODE_SIZE, KF_NODE_SIZE);

            lpDisplay->DrawSolidBox(lPosition - lOffset, lPosition + lOffset, K_NODE_COLOUR);

            const AISection* lpNextAISection = mpAISectionsData->GetAISection(lpPortal->GetLinkSectionIndex());
            u8 lu8NumNextPortals = lpNextAISection->GetPortalCount();
            u8 lu8NextPortalIndex;

            for (lu8NextPortalIndex = 0; lu8NextPortalIndex < lu8NumNextPortals; ++lu8NextPortalIndex)
            {
                const Portal* lpNextPortal = lpNextAISection->GetPortal(lu8NextPortalIndex);
                Vector3 lNextPosition = lpNextPortal->GetPosition();

                lpDisplay->DrawLine(lPosition, lNextPosition, GetSectionTypeColour(lpNextAISection));
            }
        }
    }
}

// ====================================================================================================
// DrawPortalIds  @0x82767F40
// ----------------------------------------------------------------------------------------------------
// Draw each section's index as 3D text at its first portal, distance-culled against the camera. The
// camera world position comes from the renderer; cull is on squared distance vs KF_PORTAL_CULL_DIST_SQ.
// ====================================================================================================
void RouteMapDebugComponent::DrawPortalIds(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpRouteMapModule != NULL, "mpRouteMapModule != NULL", CGS_ARTIST_UNITY_BRNROUTEMAPDEBUGCOMPONENT_CPP_FILE, 933);

    u16 luSectionIndex;
    Vector3 lCameraPos = lpDisplay->GetCameraPosition();
    Vector3 lDist;

    for (luSectionIndex = 0; luSectionIndex < mpAISectionsData->muNumSections; ++luSectionIndex)
    {
        const AISection* lpAISection = mpAISectionsData->GetAISection(luSectionIndex);
        const Portal* lpPortal;
        Vector3 lPosition;
        char lacBuff[20];

        if (lpAISection->GetPortalCount() == 0)
        {
            continue;
        }

        lDist = lpAISection->GetPortal(0)->GetPosition() - lCameraPos;
        if (rw::math::vpu::MagnitudeSquared(lDist) > KF_PORTAL_CULL_DIST_SQ)
        {
            continue;
        }

        lpPortal = lpAISection->GetPortal(0);
        lPosition = lpPortal->GetPosition();
        CgsCore::SPrintf(lacBuff, 20, "%d", luSectionIndex);
        lpDisplay->DrawText(lPosition, lacBuff, 16.0f);
    }
}

// ARTIST 0x82780138; DWARF BrnRouteMapDebugComponent.cpp:978.
void RouteMapDebugComponent::DrawHNGAsPlanes(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    // The original directly indexes the active-player cursor, with no -1 guard.
    const AICar* lpPlayerCar = &mpAIModule->maAICars[mpAIModule->mePlayerActiveRaceCarIndex];
    const u16 luSection = lpPlayerCar->GetBestSectionIndex();
    if (luSection == AICar::KI_INVALID_SECTION_INDEX)
        return;

    const AISection* lpSection = mpAISectionsData->GetAISection(luSection);
    DrawHNGSectionAsPlanes(lpDisplay, luSection);
    if (mbOnlyDrawDataForPlayerSection)
        return;

    for (s32 liPortal = 0; liPortal < lpSection->mu8NumPortals; ++liPortal)
    {
        const u16 luNeighbour = lpSection->GetPortal(static_cast<u8>(liPortal))->GetLinkSectionIndex();
        const AISection* lpNeighbour = mpAISectionsData->GetAISection(luNeighbour);
        DrawHNGSectionAsPlanes(lpDisplay, luNeighbour);
        for (s32 liNextPortal = 0; liNextPortal < lpNeighbour->mu8NumPortals; ++liNextPortal)
        {
            DrawHNGSectionAsPlanes(lpDisplay,
                lpNeighbour->GetPortal(static_cast<u8>(liNextPortal))->GetLinkSectionIndex());
        }
    }
}

// ARTIST export hole 0x827755C8, called directly at RenderWorld 0x8278C85C.
// DWARF BrnRouteMapDebugComponent.cpp:1022. This is an original separate method.
void RouteMapDebugComponent::DrawAllPortalGeometry(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpRouteMapModule != NULL, "mpRouteMapModule != NULL", CGS_ARTIST_UNITY_BRNROUTEMAPDEBUGCOMPONENT_CPP_FILE, 1024);

    u16 luSectionIndex;
    Vector3 lCameraPos = lpDisplay->GetCameraPosition();
    Vector3 lDist;

    for (luSectionIndex = 0; luSectionIndex < mpAISectionsData->muNumSections; ++luSectionIndex)
    {
        const AISection* lpAISection = mpAISectionsData->GetAISection(luSectionIndex);
        u8 lu8NumPortals = lpAISection->GetPortalCount();
        u8 lu8PortalIndex;

        if (lu8NumPortals == 0)
        {
            continue;
        }

        lDist = lpAISection->GetMiddle() - lCameraPos;
        if (rw::math::vpu::MagnitudeSquared(lDist) > KF_PORTAL_CULL_DIST_SQ)
        {
            continue;
        }

        // Original quirk: this arm reads slot zero, independently of the active
        // player cursor used by DrawHNGAsPlanes. Do not repair that distinction.
        bool lbPlayerSection = (mpAIModule->maAICars[0].GetBestSectionIndex() == luSectionIndex);
        if (mbOnlyDrawDataForPlayerSection && !lbPlayerSection)
        {
            continue;
        }

        for (lu8PortalIndex = 0; lu8PortalIndex < lu8NumPortals; ++lu8PortalIndex)
        {
            const Portal* lpPortal = lpAISection->GetPortal(lu8PortalIndex);
            BrnAIDebugUtils::DrawPortalGeometry(lpDisplay, lpPortal, lbPlayerSection);
        }
    }
}

// ====================================================================================================
// GetSectionColour  @0x82775780
// ----------------------------------------------------------------------------------------------------
// Dispatch on the active colour mode (0x82775790 loads miMapColourMode): 1 -> by type, 2 -> by speed,
// anything else -> the normal colour.
// ====================================================================================================
RGBA RouteMapDebugComponent::GetSectionColour(s32 /*liColourMode*/, const AISection* lpSection) const
{
    switch (miMapColourMode)
    {
    case 1:
        return GetSectionTypeColour(lpSection);
    case 2:
        return GetSectionSpeedColour(lpSection);
    default:
        return K_NORMAL_COLOUR;
    }
}

// ====================================================================================================
// GetSectionTypeColour  @0x82768120
// ----------------------------------------------------------------------------------------------------
// Colour a section by its mx8Flags (+0x17). The bit precedence is read straight off the asm's
// rlwinm/cmplwi chain: 0x04 first, then 0x01, 0x02, (0x40 -> portal colour), 0x08, then 0x20 ->
// portal colour, else the normal colour.
// ====================================================================================================
RGBA RouteMapDebugComponent::GetSectionTypeColour(const AISection* lpAISection) const
{
    if (lpAISection->IsInAir())
    {
        return rw::RGBA(0, 255, 255, 255);
    }
    if (lpAISection->IsShortcut())
    {
        return rw::RGBA(255, 0, 0, 255);
    }
    if (lpAISection->IsNoReset())
    {
        return rw::RGBA(0, 0, 255, 255);
    }
    if (lpAISection->IsAIShortcut())
    {
        return rw::RGBA(255, 0, 255, 255);
    }
    if (lpAISection->IsSplit())
    {
        return rw::RGBA(255, 128, 0, 255);
    }
    if (lpAISection->IsTerminator())
    {
        return rw::RGBA(255, 0, 255, 255);
    }

    return K_NORMAL_COLOUR;
}

// ====================================================================================================
// GetSectionSpeedColour  @0x827681C8
// ====================================================================================================
RGBA RouteMapDebugComponent::GetSectionSpeedColour(const AISection* lpSection) const
{
    CGS_ASSERT_AT(lpSection->muSpeed < E_SECTION_SPEED_COUNT, "muSpeed < E_SECTION_SPEED_COUNT", CGS_ARTIST_AISECTIONSDATA_H_FILE, 907);

    // ARTIST jump table at 0x82768234 and RGBA immediates at 0x82768248..0x82768284.
    switch (lpSection->muSpeed)
    {
    case 0: return rw::RGBA(255, 0, 0, 255);
    case 1: return rw::RGBA(255, 128, 0, 255);
    case 2: return rw::RGBA(255, 255, 0, 255);
    case 3: return rw::RGBA(192, 255, 0, 255);
    case 4: return rw::RGBA(0, 255, 0, 255);
    default: return rw::RGBA(255, 255, 255, 255);
    }
}

// ARTIST 0x827757F0. The export's Hex-Rays signature is register-soup; its VMX128
// stream loads the by-value centre from v1, expands lfSize, then calls the scalar
// DrawBox wrapper with the two min/max corners and forwards lColour unchanged.
void RouteMapDebugComponent::DrawPoint(CgsDev::Debug2DImmediateRender* lpDisplay,
                                       Vector2 lPosition, f32 lfSize, RGBA lColour) const
{
    lpDisplay->DrawBox(lPosition.GetX() - lfSize, lPosition.GetY() - lfSize,
                       lPosition.GetX() + lfSize, lPosition.GetY() + lfSize, lColour);
}

// ====================================================================================================
// DrawX  @0x827682A8
// ----------------------------------------------------------------------------------------------------
// Two crossing segments forming an 'X' centred on lv2Centre, each arm of half-extent lfSize.
// ====================================================================================================
void RouteMapDebugComponent::DrawX(CgsDev::Debug2DImmediateRender* lpDisplay,
                                   Vector2 lPosition, f32 lfSize, RGBA lColour) const
{
    lpDisplay->DrawLine(lPosition + Vector2(-lfSize, -lfSize), lPosition + Vector2(lfSize, lfSize), lColour);
    lpDisplay->DrawLine(lPosition + Vector2(-lfSize, lfSize), lPosition + Vector2(lfSize, -lfSize), lColour);
}

// ====================================================================================================
// ToMapCoords
// ----------------------------------------------------------------------------------------------------
// World to minimap: scale then offset. A 3D point maps its ground-plane (x, z).
// ====================================================================================================
Vector2 RouteMapDebugComponent::ToMapCoords(Vector2 lPosition) const
{
    return (lPosition * mfMapScale) + Vector2(mfMapOffsetX, mfMapOffsetY);
}

Vector2 RouteMapDebugComponent::ToMapCoords(Vector3 lPosition) const
{
    return ToMapCoords(Vector2(lPosition.GetX(), lPosition.GetZ()));
}

// ARTIST 0x827758F0; DWARF BrnRouteMapDebugComponent.cpp:1265.
void RouteMapDebugComponent::DrawHNGSectionAsPlanes(CgsDev::Debug3DImmediateRender* lpDisplay,
                                                   u16 luSectionIndex) const
{
    const AISection* lpSection = mpAISectionsData->GetAISection(luSectionIndex);
    for (s32 liLine = 0; liLine < lpSection->muNumNoGoLines; ++liLine)
    {
        const u16 luLine = static_cast<u16>(liLine);
        CGS_ASSERT_AT(luLine < lpSection->muNumNoGoLines, "luHNGLineIndex < muNumNoGoLines", CGS_ARTIST_AISECTIONSDATA_H_FILE, 894);
        const BoundaryLine& lrLine = lpSection->mpaNoGoLines[luLine];
        const f32 lfMiddleY = lpSection->GetMiddle().GetY().GetFloat();
        const Vector3 lBottomStart(lrLine.GetX(0), lfMiddleY - 20.0f, lrLine.GetY(0));   // 20.0f flt_820C4890, 10.0f flt_820C4150
        const Vector3 lTopStart(lrLine.GetX(0), lfMiddleY + 10.0f, lrLine.GetY(0));
        const Vector3 lTopEnd(lrLine.GetX(1), lfMiddleY + 10.0f, lrLine.GetY(1));
        const Vector3 lBottomEnd(lrLine.GetX(1), lfMiddleY - 20.0f, lrLine.GetY(1));
        lpDisplay->DrawSolidQuad(lBottomStart, lTopStart, lTopEnd, lBottomEnd,
                                 rw::RGBA(255, 64, 0, 128));
        lpDisplay->DrawSolidQuad(lBottomEnd, lTopEnd, lTopStart, lBottomStart,
                                 rw::RGBA(255, 0, 64, 128));
    }
}

// ====================================================================================================
// DrawAISectionInfo
// ----------------------------------------------------------------------------------------------------
// A circle on the minimap at the chosen section's middle and a line with its index, id, the link
// section of each portal and its world middle.
// ====================================================================================================
void RouteMapDebugComponent::DrawAISectionInfo(CgsDev::Debug2DImmediateRender* lpDisplay, u16 luAISectionIndex)
{
    const AISection* lpAISection = mpAISectionsData->GetAISection(luAISectionIndex);
    Vector2 lMapPosition = ToMapCoords(lpAISection->GetMiddle());
    CgsDev::SimpleStrStream lStrStream;
    s32 liPortalIndex;

    lpDisplay->DrawCircle(lMapPosition, 2.0f, 5, rw::RGBA(255, 255, 255, 255));

    lStrStream << "Index: " << luAISectionIndex << ", ID: " << lpAISection->GetId() << ", Links: ";
    for (liPortalIndex = 0; liPortalIndex < lpAISection->GetPortalCount(); ++liPortalIndex)
    {
        lStrStream << lpAISection->GetPortal(static_cast<u8>(liPortalIndex))->GetLinkSectionIndex() << " ";
    }

    lStrStream << ", Position: " << lpAISection->GetMiddle();

    lpDisplay->DrawText(lStrStream.GetBuffer(), 50.0f, 100.0f, 16.0f, rw::RGBA(255, 255, 255, 255));
}

// ====================================================================================================
// Advance100SectionsCallback  @0x82768380
// ----------------------------------------------------------------------------------------------------
// Debug-menu "+100 Sections" action: lpUserData is the component; bump miAISectionIndex (+0x3C) by
// 100. (The X360 reads/writes guest +0x3C directly on the user-data pointer.)
// ====================================================================================================
void RouteMapDebugComponent::Advance100SectionsCallback(void* lpUserData)
{
    RouteMapDebugComponent* lpComponent = static_cast<RouteMapDebugComponent*>(lpUserData);
    lpComponent->miAISectionIndex += 100;
}

// ====================================================================================================
// Back100SectionsCallback  @0x82768390 (ARTIST export hole)
// ----------------------------------------------------------------------------------------------------
// The callback subtracts 100 directly from +0x3C; there is no lower-bound clamp in the image.
// ====================================================================================================
void RouteMapDebugComponent::Back100SectionsCallback(void* lpUserData)
{
    RouteMapDebugComponent* lpComponent = static_cast<RouteMapDebugComponent*>(lpUserData);
    lpComponent->miAISectionIndex -= 100;
}

}
