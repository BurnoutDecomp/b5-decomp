// ============================================================================
// Bodies for the Traffic debug page, reconstructed from BURNOUT_X360_ARTIST.XEX.
// This batch restores the original 108 registrations and metadata, component and module
// lifecycle, update/render/callback paths, telemetry writers, and attested draw helpers.
// Each production body is checked against its ARTIST pseudocode/assembly; the page/storage
// and bounded reader map is in scratch/DEBUG_MENU_1011/traffic_batch/.
// Keep original declarations without an attested live dispatch inert; in particular, do
// not revive the spontaneous-cone or dump-log declarations.
// ============================================================================

#define CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS
#define CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/TrafficEntityModule/BrnTrafficDebugComponent.cpp"
#define CGS_ARTIST_ABS_BRNTRAFFICENTITYMODULE_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\BrnTrafficEntityModule.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#undef CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficDebugComponent.h"
#include "SharedClasses/Traffic/BrnTrafficSection.h"       // Section, LaneRung, Neighbour
#include "SharedClasses/Traffic/BrnTrafficHull.h"          // Hull, Junction and rung arrays
#include "SharedClasses/Traffic/BrnTrafficDataResourceType.h" // TrafficData counts, vehicle and kill-zone tables
#include "SharedClasses/Traffic/BrnTrafficPvs.h"           // active-hull grid dimensions
#include "SharedClasses/Traffic/BrnTrafficKillZone.h"      // KillZone, KillZoneRegion
#include "SharedClasses/Traffic/BrnTrafficLightTrigger.h"  // LightTriggerStartData
#include "SharedClasses/Traffic/Junctions/BrnJunctionLogicBox.h" // JunctionLogicBox
#include "SharedClasses/Traffic/Junctions/BrnTrafficStopLine.h" // StopLine
#include "GameShared/GameClasses/Core/CgsID.h"           // CgsIDUnCompress
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.h"   // GetHull / GetHullRuntime / maaRaceCarHulls
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficConstants.h"      // traffic capacities / sentinels
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficParam.h"          // Param, transforms, history and slow data
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"        // Vehicle, Axle and VehicleAxles
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicleTypeRuntime.h" // bounds and articulation pivots
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficFuzzyLogicBehaviours.h" // fuzzy debug toggle
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficHullRuntime.h"    // IsStoplineRed / GetSectionSpanVehicleCount
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficPhysicsInfo_Inline.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                                    // CgsCore::SPrintf
#include "GameShared/GameClasses/Development/CgsStrStream.h"                               // CgsDev::StrStream
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h"                    // TestLineSphere
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "rw/core/stdc/stdc.h"                                                            // ConvertI64ToA
#include "rw/math/vpu/matrix44_operation.h"                                               // full Matrix44 inverse
#include "rw/math/vpu/matrix44affine_operation.h"                                         // SLerpDetail reciprocal estimates
#include "rw/math/vpu/vector2_operation.h"                                                 // Vector2 operator+=
#include "rw/math/vpu/vector3_operation.h"                                                 // Cross / Dot / operator+-*

#include <cmath>                                     // sqrt / fabs / floor / fma
#include <cstdio>                                    // sprintf
#include <cstring>                                   // strcpy

#include <xtl.h>
#include <xboxmath.h>

namespace BrnTraffic
{
// ARTIST OnActivate @0x82762530 registers these global cells directly. Their exact
// console addresses/defaults are retained; no extra traffic consumer is invented here.
// Their names are the DWARF ones: separate float32_t globals of namespace BrnTraffic
// defined in BrnTrafficTweakConstants.cpp:27-57 (a file this tree does not have), not one
// table; the PS3 OnActivate (0x995684) registers the same names in the same order under
// the same labels. The unregistered DWARF neighbours fill the address gaps (e.g.
// KF_RACECAR_CHECK_KICK_BIAS :48 = -20.0 at 0x82F3002C). The menu does not register the first
// one below; VehicleManager::DecideOutcomeOfRaceCarTrafficContact reads it (0x825C7338).
f32 KF_MAX_MASS_FOR_TRAFFIC_CHECKING = 5000.0f;                      // X360 0x82F2FFF0, DWARF BrnTrafficTweakConstants.cpp:30
f32 KF_CHECK_SIDE_RAM_PROPORTION = 0.15f;                            // X360 0x82F2FFEC, DWARF BrnTrafficTweakConstants.cpp:28
f32 KF_CHECK_SIDE_RAM_MIN_STRENGTH = 0.04f;                          // X360 0x82F2FF94, DWARF BrnTrafficTweakConstants.cpp:27
f32 KF_MIN_STRENGTH_STAT_FOR_TRAFFIC_CHECK = 0.0f;                   // X360 0x8300D018, DWARF BrnTrafficTweakConstants.cpp:29
f32 KF_AFTER_CHECK_FIRST_RAM_MIN_STRENGTH = 0.01f;                   // X360 0x82F2FFFC, DWARF BrnTrafficTweakConstants.cpp:35
f32 KF_AFTER_CHECK_FIRST_RAM_MAX_STRENGTH = 0.05f;                   // X360 0x82F30000, DWARF BrnTrafficTweakConstants.cpp:36
f32 KF_AFTER_SLAM_FIRST_RAM_MIN_STRENGTH = 0.01f;                    // X360 0x82F30004, DWARF BrnTrafficTweakConstants.cpp:37
f32 KF_AFTER_SLAM_FIRST_RAM_MAX_STRENGTH = 0.05f;                    // X360 0x82F30008, DWARF BrnTrafficTweakConstants.cpp:38
f32 KF_AFTER_CHECK_FIRST_RAM_DECAY = 0.15f;                          // X360 0x82F3000C, DWARF BrnTrafficTweakConstants.cpp:39
f32 KF_AFTER_CHECK_MIN_SWERVE_TIME = 0.4f;                           // X360 0x82F30010, DWARF BrnTrafficTweakConstants.cpp:40
f32 KF_AFTER_CHECK_MAX_SWERVE_TIME = 1.0f;                           // X360 0x82F30014, DWARF BrnTrafficTweakConstants.cpp:41
f32 KF_AFTER_CHECK_FLIPOUT_RAM_SPIN_MIN_STRENGTH = 0.04f;            // X360 0x82F30018, DWARF BrnTrafficTweakConstants.cpp:42
f32 KF_AFTER_CHECK_FLIPOUT_RAM_SPIN_MAX_STRENGTH = 0.06f;            // X360 0x82F3001C, DWARF BrnTrafficTweakConstants.cpp:43
f32 KF_AFTER_CHECK_FLIPOUT_RAM_FLIP_MIN_STRENGTH = 0.07f;            // X360 0x82F30020, DWARF BrnTrafficTweakConstants.cpp:44
f32 KF_AFTER_CHECK_FLIPOUT_RAM_FLIP_MAX_STRENGTH = 0.09f;            // X360 0x82F30024, DWARF BrnTrafficTweakConstants.cpp:45
f32 KF_RACECAR_CHECK_KICK = 0.5f;                                    // X360 0x82F30028, DWARF BrnTrafficTweakConstants.cpp:47
f32 KF_MAX_PLAYER_SPEED_FOR_TRAFFIC_JAMS_MPH = 20.0f;                // X360 0x82F30030, DWARF BrnTrafficTweakConstants.cpp:50
f32 KF_MAX_PLAYER_DRIVING_SLOW_TIME_FOR_TRAFFIC_JAM = 3.0f;          // X360 0x82F30034, DWARF BrnTrafficTweakConstants.cpp:51
f32 KF_MAX_TIME_SINCE_HULL_CHANGE_FOR_TRAFFIC_JAM = 30.0f;           // X360 0x82F30038, DWARF BrnTrafficTweakConstants.cpp:52

// Namespace-scope debug colours, DWARF BrnTrafficDebugComponent.cpp:62-:81 (names and order). ARTIST keeps
// them in .data from X360 0x82F300C8 on (one packed ABGR word each, read by lwz at every use), so a use is a
// load and not an immediate.
// DWARF BrnTrafficDebugComponent.cpp:53-93 (names and order). ARTIST keeps the referenced ones in one .rdata run,
// 0x820C0F40..0x820C0F68, in this order; KF_DBG_RENDER_CULL_DISTANCE (:58) is not in the run (nothing reads it).
const f32 KF_PARAM_DEBUG_SIZE = 0.3f;                         // :53, 0x820C0F40
const f32 KF_PARAM_LINK_OFFSET = 0.5f;                        // :54, 0x820C0F44
const f32 KF_SECTION_CURVE_PARAM_TESS = 0.125f;               // :56, 0x820C0F48
const f32 KF_KILLZONE_RENDER_HEIGHT = 3.5f;                   // :60, 0x820C0F4C

const rw::RGBA KU_SEGMENT_COLOUR(0, 255, 255, 255);           // :62, 0x82F300C8 = 0xFFFFFF00
const rw::RGBA KU_SECTION_COLOUR(255, 255, 0, 255);           // :63, 0x82F300CC = 0xFF00FFFF
const rw::RGBA KU_SECTION_CURVE_COLOUR(0, 127, 255, 255);     // :64, 0x82F300D0 = 0xFFFF7F00
const rw::RGBA KU_SPLITTER_COLOUR(0, 0, 255, 255);            // :65, 0x82F300D4 = 0xFFFF0000
const rw::RGBA KU_PARAM_COLOUR(0, 255, 0, 255);               // :66, 0x82F300D8 = 0xFF00FF00
const rw::RGBA KU_PARAM_VEHICLE_LINK_COLOUR(64, 0, 128, 255); // :67, 0x82F300DC = 0xFF800040
const rw::RGBA KU_PARAM_PARAM_LINK_FWD_COLOUR(240, 0, 64, 255);  // :68, 0x82F300E0 = 0xFF4000F0
const rw::RGBA KU_PARAM_PARAM_LINK_BACK_COLOUR(64, 0, 240, 255); // :69, 0x82F300E4 = 0xFFF00040
const rw::RGBA K_STOPLINE_STOP_COLOUR(255, 0, 0, 255);        // :70, 0x82F300E8 = 0xFF0000FF
const rw::RGBA K_STOPLINE_GO_COLOUR(0, 255, 0, 255);          // :71, 0x82F300EC = 0xFF00FF00
const rw::RGBA KU_VEHICLE_COLOUR_CAR(255, 0, 0, 255);         // :78, 0x82F300F0 = 0xFF0000FF
const rw::RGBA KU_VEHICLE_COLOUR_VAN(0, 255, 0, 255);         // :79, 0x82F300F4 = 0xFF00FF00
const rw::RGBA KU_VEHICLE_COLOUR_BUS(0, 0, 255, 255);         // :80, 0x82F300F8 = 0xFFFF0000
const rw::RGBA KU_VEHICLE_COLOUR_TRAIN(170, 0, 170, 255);     // :81, 0x82F300FC = 0xFFAA00AA

const f32 KF_ARROWHEAD_PROPORTION = 0.05f;                    // :83, 0x820C0F50
const f32 KF_MAX_ARROWHEAD_SIZE = 0.5f;                       // :84, 0x820C0F54

const f32 KF_HULLMAP_TOP = 80.0f;                             // :86, 0x820C0F58
const f32 KF_HULLMAP_BOTTOM = 250.0f;                         // :87, 0x820C0F5C
const f32 KF_HULLMAP_LEFT = 80.0f;                            // :88, 0x820C0F60
const f32 KF_HULLMAP_RIGHT = 250.0f;                          // :89, 0x820C0F64
const rw::RGBA KU_HULLMAP_LINE_COLOUR(0, 0, 0, 255);          // :90, 0x82F30100 = 0xFF000000
const rw::RGBA KU_HULLMAP_ACTIVE_COLOUR(0, 255, 255, 136);    // :91, 0x82F30104 = 0x88FFFF00

const f32 KF_DEBUG_TEXT_SIZE = 12.0f;                         // :93, 0x820C0F68

// DWARF BrnTrafficDebugComponent.cpp:95 `const StringList[8] KA_AIRRAMTYPE_NAMES`; 0x820C0F70..0x820C0FAF, eight rows
// and no terminator row (the word after it, 0x820C0FB0, is the 3.0f of the next member).
const CgsDev::DebugUI::StringList KA_AIRRAMTYPE_NAMES[8] =
{
    { 0, "SPIN CW FRONT" },
    { 1, "SPIN CW REAR" },
    { 2, "SPIN CCW FRONT" },
    { 3, "SPIN CCW REAR" },
    { 4, "ROLL LEFT" },
    { 5, "ROLL RIGHT" },
    { 6, "SPIN OUT" },
    { 7, "TEST" },
};


// 0x8274FB18; DecFIGS BrnTrafficDebugComponent.cpp:128. Neither the factor nor the channels are clamped.
rw::RGBA Lerp(const rw::RGBA& lColourA, const rw::RGBA& lColourB, const f32 lfT)
{
    const f32 lfR1 = lColourA.GetRed() / 255.0f;     // 1/255: 0x82010C1C
    const f32 lfG1 = lColourA.GetGreen() / 255.0f;
    const f32 lfB1 = lColourA.GetBlue() / 255.0f;
    const f32 lfA1 = lColourA.GetAlpha() / 255.0f;

    const f32 lfR2 = lColourB.GetRed() / 255.0f;
    const f32 lfG2 = lColourB.GetGreen() / 255.0f;
    const f32 lfB2 = lColourB.GetBlue() / 255.0f;
    const f32 lfA2 = lColourB.GetAlpha() / 255.0f;

    return rw::RGBA(static_cast<u8>(((lfR2 - lfR1) * lfT + lfR1) * 255.0f),    // 0x82010C20
                    static_cast<u8>(((lfG2 - lfG1) * lfT + lfG1) * 255.0f),
                    static_cast<u8>(((lfB2 - lfB1) * lfT + lfB1) * 255.0f),
                    static_cast<u8>(((lfA2 - lfA1) * lfT + lfA1) * 255.0f));
}

// @ 0x8274FC70. Run the base DebugComponent ctor (the leading "BaseCollisionGenerator::
// Destruct" in the pseudocode is the COMDAT-folded CgsDev::DebugComponent::Construct),
// assert + stash the owning module, default the cull distance to 200, clear every draw
// toggle, set the action inputs to their sentinels, copy "DEFAULT" into the override-
// vehicle name, and seed the four pool counters (and the picked-vehicle id) to -1.
void DebugComponent::Construct(TrafficEntityModule* lpModule)
{
    CgsDev::DebugComponent::Construct();   // ARTIST 0x8274FC8C (folded at 0x8284CB38)
    CGS_ASSERT_AT(lpModule != 0, "lpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 165);
    mpModule = lpModule;                       // +0x0C

    mfRenderCullDistance = 200.0f;             // +0x10

    // The stores follow ARTIST's order (0x8274FCBC..0x8274FDB0), which the PS3 build
    // shares (0x98C7AC): the XDK keeps the source order of constant stores.
    mbDrawSegments             = false;        // +0x14
    mbDrawSections             = false;        // +0x15
    mbDrawSectionCurves        = false;        // +0x16
    mbDrawSplitters            = false;        // +0x1B
    mbDrawNeighbours           = false;        // +0x17
    mbDrawJunctions            = false;        // +0x18
    mbDrawStopLines            = false;        // +0x19
    mbDrawStartLines           = false;        // +0x1A
    mbDrawParams               = false;        // +0x1C
    mbDrawLerpedParams         = false;        // +0x1D
    mbDrawParamBehaviours      = false;        // +0x1E
    mbDrawParamTrails          = false;        // +0x20
    mbDrawParamSlowData        = false;        // +0x1F
    mbDrawVehicles             = false;        // +0x21
    mbDrawNonCollidableVehicles= false;        // +0x22
    mbDrawCollidableVehicles   = false;        // +0x23
    mbDrawPhysicalVehicleState = false;        // +0x24
    mbDrawVehicleManoeuvres    = false;        // +0x26
    mbDrawStuckDetection       = false;        // +0x25
    mbDrawParamVehicleLinks    = false;        // +0x27
    mbDrawParamParamLinks      = false;        // +0x28
    mbDrawNearestVehicleId     = false;        // +0x29
    mbDrawVehicleIds           = false;        // +0x2A
    mbDrawActiveHulls          = false;        // +0x2B
    mbDrawPlayerHullId         = false;        // +0x2C
    mbDrawAllKillZones         = false;        // +0x2D
    mbDrawRecentKillZones      = false;        // +0x2E
    mbDrawSpontaneousCones     = false;        // +0x2F
    mbDrawFrontArticPoints     = false;        // +0x31
    mbDrawRearArticPoints      = false;        // +0x30
    mbDrawAxles                = false;        // +0x32
    mbDrawHorns                = false;        // +0x33
    mbDrawAvoidance            = false;        // +0x69
    mbDrawAvoidanceAllShit     = false;        // +0x6A
    mbDrawPressure             = false;        // +0x6B
    mbUseCameraPosition        = false;        // +0x34
    miHullToDrawFor            = -1;           // +0x38
    miAirRamTypeToFire         = 0;            // +0x3C
    muKillZoneToFire           = 0;            // +0x40
    muDummyVehicleName         = 0;            // +0x44

    // The override-vehicle name defaults to "DEFAULT" through CgsCore::StrCpy (DWARF lists it as
    // a function of the BrnTrafficUnity2 CU): its inlined body keeps the source in a parameter,
    // so the XDK's strcpy expands to the byte-copy loop at ARTIST 0x8274FD80 instead of folding
    // the literal into an ld/std pair; the buffer-size assert folds away (7 < 13).
    CgsCore::StrCpy(macOverrideVehicleName, sizeof(macOverrideVehicleName), "DEFAULT");

    miNumPurgatoryParams       = -1;           // +0x5C
    miNumFreeParams            = -1;           // +0x60
    miNumActiveParams          = -1;           // +0x58
    miNumActiveHulls           = -1;           // +0x64
    mbDrawVehicleSwervingDebug = false;        // +0x68
    mbDrawJunctionFUPDetection = false;        // +0x6C
    muCurrentVehicleToPick     = static_cast<u32>(-1); // +0x70
}

// Three instructions, identical-code-folded with another component's Destruct: drop the
// owning-module back pointer (+0x0C), then tail into the base DebugComponent::Destruct.
// Unlike the race-car components it does not assert the pointer first.
void DebugComponent::Destruct()
{
    mpModule = 0;
    CgsDev::DebugComponent::Destruct();
}

// @ 0x82760AA8. Per-frame update -- the X360 is a single `b UpdateStats` tail call.
void DebugComponent::Update()
{
    UpdateStats();
}

// @0x82763E78. Preserve the original X360 dispatch order and route each toggle to its
// recovered draw consumer.
void DebugComponent::RenderWorld(CgsDev::Debug3DImmediateRender* lpDisplay)
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 297);

    if (mbDrawSegments)              DrawSegments(lpDisplay);
    if (mbDrawSections)              DrawSections(lpDisplay);
    if (mbDrawSectionCurves)         DrawSectionCurves(lpDisplay);
    if (mbDrawNeighbours)            DrawNeighbours(lpDisplay);
    if (mbDrawJunctions)             DrawJunctions(lpDisplay);
    if (mbDrawStopLines)             DrawStopLines(lpDisplay);
    if (mbDrawStartLines)            DrawStartLines(lpDisplay);
    if (mbDrawSplitters)             DrawSplitters(lpDisplay);
    if (mbDrawParams)                DrawParams(lpDisplay);
    if (mbDrawLerpedParams)          DrawLerpedParams(lpDisplay);
    if (mbDrawParamBehaviours)       DrawParamBehaviours(lpDisplay);
    if (mbDrawParamSlowData)         DrawParamSlowData(lpDisplay);
    if (mbDrawParamTrails)           DrawParamTrails(lpDisplay);
    if (mbDrawVehicles)              DrawVehicles(lpDisplay);
    if (mbDrawNonCollidableVehicles) DrawNonCollidableVehicles(lpDisplay);
    if (mbDrawCollidableVehicles)    DrawCollidableVehicles(lpDisplay);
    if (mbDrawPhysicalVehicleState)  DrawPhysicalVehicleState(lpDisplay);
    if (mbDrawStuckDetection)        DrawStuckDetection(lpDisplay);
    if (mbDrawVehicleManoeuvres)     DrawVehicleManoeuvres(lpDisplay);
    if (mbDrawParamVehicleLinks)     DrawParamVehicleLinks(lpDisplay);
    if (mbDrawParamParamLinks)       DrawParamParamLinks(lpDisplay);
    if (mbDrawNearestVehicleId)      DrawNearestVehicleId(lpDisplay);
    if (mbDrawVehicleIds)            DrawVehicleIds(lpDisplay);
    if (mbDrawAllKillZones)          DrawAllKillZones(lpDisplay);
    if (mbDrawRecentKillZones)       DrawRecentKillZones(lpDisplay);
    if (mbDrawFrontArticPoints)      DrawFrontArticPoints(lpDisplay);
    if (mbDrawRearArticPoints)       DrawRearArticPoints(lpDisplay);
    if (mbDrawAxles)                 DrawAxles(lpDisplay);
    if (mbDrawHorns)                 DrawHorns(lpDisplay);
    if (mbDrawAvoidance)             DrawAvoidance(lpDisplay);
    if (mpModule->mFuzzyBehaviours.mbDEBUGRenderParamScores)
        DrawFuzzyLogic(lpDisplay);
    if (mpModule->mbDEBUGShowtimeStuff)
        DrawShowtime(lpDisplay);
    if (mbDrawPressure)              DrawPressure(lpDisplay);
    if (mbDrawVehicleSwervingDebug)  DrawVehicleSwervingDebugging(lpDisplay);

    if (mbDrawJunctionFUPDetection)  DrawJunctionFUPDetection(lpDisplay);

    if (mpModule->mbDEBUGPickVehicleFromCamera)
        DrawPickedVehicle(lpDisplay);
}

// @0x82760AB0. Preserve the X360 HUD ordering and its module-owned perfmon gate.
void DebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay)
{
    CGS_ASSERT_AT(mpModule != 0,
        "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 495 /* ARTIST 0x82760AE0 */);

    if (mbDrawPlayerHullId)
        DrawPlayerCarHullId(lpDisplay);
    if (mbDrawActiveHulls)
        DrawActiveHulls(lpDisplay);
    if (mpModule->mbDEBUGRenderSpecialPerfmons)
        RenderPerformanceTable(lpDisplay);
}

// ARTIST 0x82754038. Assembly multiplies screen width by 0.5 before adding 50;
// Hex-Rays loses the vector result and prints the misleading expression 0.5+50.
void DebugComponent::RenderPerformanceTable(CgsDev::Debug2DImmediateRender* lpRender)
{
    const f32 lrDrawPositionX = VecFloat((lpRender->GetVirtualScreenSize().GetX() * 0.5f).GetFloat() + 50.0f /* 0x820138DC */);
    const f32 lrDrawPositionY = 100.0f;
    const f32 lrFontSize = 16.0f;
    const rw::RGBA lColourNormal(255, 255, 255, 255);

    lpRender->DrawText("Traffic [special]", lrDrawPositionX, 76.0f, 24.0f, lColourNormal);

    lpRender->DrawText("Current", lrDrawPositionX + 200.0f, 84.0f, lrFontSize, lColourNormal);
    lpRender->DrawText("Average", lrDrawPositionX + 270.0f, 84.0f, lrFontSize, lColourNormal);
    lpRender->DrawText("Min/Max", lrDrawPositionX + 340.0f, 84.0f, lrFontSize, lColourNormal);
    lpRender->DrawText("Calls", lrDrawPositionX + 410.0f, 84.0f, lrFontSize, lColourNormal);

    lpRender->DrawText("DECISION", lrDrawPositionX, lrDrawPositionY, lrFontSize, lColourNormal);
    RenderPerfmon(lpRender, &mpModule->mPostPhysPerfmonData_Decision, lrDrawPositionX, 116.0f, lrFontSize);
    RenderPerfmon(lpRender, &mpModule->mParamPerfmonData_Decision, lrDrawPositionX, 132.0f, lrFontSize);
    RenderPerfmon(lpRender, &mpModule->mVehiclePerfmonData_Decision, lrDrawPositionX, 148.0f, lrFontSize);

    lpRender->DrawText("NON-DECISION", lrDrawPositionX, 180.0f, lrFontSize, lColourNormal);
    RenderPerfmon(lpRender, &mpModule->mPostPhysPerfmonData_NonDecision, lrDrawPositionX, 196.0f, lrFontSize);
    RenderPerfmon(lpRender, &mpModule->mParamPerfmonData_NonDecision, lrDrawPositionX, 212.0f, lrFontSize);
    RenderPerfmon(lpRender, &mpModule->mVehiclePerfmonData_NonDecision, lrDrawPositionX, 228.0f, lrFontSize);
}

// ARTIST 0x8274FDD0. The last float is the font scale, not a column width.
void DebugComponent::RenderPerfmon(CgsDev::Debug2DImmediateRender* lpDisplay,
                                    const CgsDev::PerfMonCpuMonitorData* lpData,
                                    f32 lfX, f32 lfY, f32 lfScale)
{
    const CgsDev::RGBA lColour = rw::RGBA(255, 255, 255, 255);
    lpDisplay->DrawText(lpData->mpcName, lfX, lfY, lfScale, lColour);
    char lacText[32];
    CgsCore::SPrintf(lacText, sizeof(lacText), "%.03f", lpData->mfCurrentValue);
    lpDisplay->DrawText(lacText, lfX + 200.0f, lfY, lfScale, lColour);
    CgsCore::SPrintf(lacText, sizeof(lacText), "%.03f", lpData->mfAverageValue);
    lpDisplay->DrawText(lacText, lfX + 270.0f, lfY, lfScale, lColour);
    CgsCore::SPrintf(lacText, sizeof(lacText), "%.03f", lpData->mfMinMaxValue);
    lpDisplay->DrawText(lacText, lfX + 340.0f, lfY, lfScale, lColour);
    CgsCore::SPrintf(lacText, sizeof(lacText), "%d", lpData->miNumCalls);
    lpDisplay->DrawText(lacText, lfX + 410.0f, lfY, lfScale, lColour);
}

// @ 0x8274FF28. The debug-menu page name.
const char* DebugComponent::GetName() const
{
    return "Traffic";
}

// @0x82762530. Keep all 108 original rows, their overload/tag choice, group, metadata,
// callbacks, and the two range writes whose X360 pointer argument targets the hull selector.
void DebugComponent::OnActivate()
{
    RegisterVariable(&mpModule->mbDEBUGTurnTrafficOff, "", "Turn traffic off");

    RegisterVariable(&mpModule->miDEBUGOverBudgetness, "Stats", "Over budget-ness");
    SetReadOnly(&mpModule->miDEBUGOverBudgetness, true);
    RegisterVariable(&miNumActiveParams, "Stats", "Active params");
    SetReadOnly(&miNumActiveParams, true);
    RegisterVariable(&miNumFreeParams, "Stats", "Free params");
    SetReadOnly(&miNumFreeParams, true);
    RegisterVariable(&miNumPurgatoryParams, "Stats", "Purgatory params");
    SetReadOnly(&miNumPurgatoryParams, true);
    RegisterVariable(&miNumActiveHulls, "Stats", "Active hulls");
    SetReadOnly(&miNumActiveHulls, true);

    RegisterVariable(&miAirRamTypeToFire, "Air Rams", "Type");
    SetRange(&miAirRamTypeToFire, 0, 7);
    SetOptions(&miAirRamTypeToFire, KA_AIRRAMTYPE_NAMES);
    RegisterFunction(&DebugComponent::FireAirRam, this, "Air Rams", "Fire!");

    RegisterVariable(&KF_CHECK_SIDE_RAM_PROPORTION, "Checking", "Side ram proportion");
    RegisterVariable(&KF_CHECK_SIDE_RAM_MIN_STRENGTH, "Checking", "Side ram strength");
    RegisterVariable(&KF_MIN_STRENGTH_STAT_FOR_TRAFFIC_CHECK, "Checking", "Min strength stat for traffic check");
    RegisterVariable(&KF_AFTER_CHECK_FIRST_RAM_MIN_STRENGTH, "Checking", "After check min first ram strength");
    RegisterVariable(&KF_AFTER_CHECK_FIRST_RAM_MAX_STRENGTH, "Checking", "After check max first ram strength");
    RegisterVariable(&KF_AFTER_SLAM_FIRST_RAM_MIN_STRENGTH, "Checking", "After slam min first ram strength");
    RegisterVariable(&KF_AFTER_SLAM_FIRST_RAM_MAX_STRENGTH, "Checking", "After slam max first ram strength");
    RegisterVariable(&KF_AFTER_CHECK_FIRST_RAM_DECAY, "Checking", "After check first ram decay");
    RegisterVariable(&KF_AFTER_CHECK_MIN_SWERVE_TIME, "Checking", "After check min swerve time (seconds)");
    RegisterVariable(&KF_AFTER_CHECK_MAX_SWERVE_TIME, "Checking", "After check max swerve time (seconds)");
    RegisterVariable(&KF_AFTER_CHECK_FLIPOUT_RAM_SPIN_MIN_STRENGTH, "Checking", "After check flipout spin min ram strength");
    RegisterVariable(&KF_AFTER_CHECK_FLIPOUT_RAM_SPIN_MAX_STRENGTH, "Checking", "After check flipout spin max ram strength");
    RegisterVariable(&KF_AFTER_CHECK_FLIPOUT_RAM_FLIP_MIN_STRENGTH, "Checking", "After check flipout flip min ram strength");
    RegisterVariable(&KF_AFTER_CHECK_FLIPOUT_RAM_FLIP_MAX_STRENGTH, "Checking", "After check flipout flip max ram strength");
    RegisterVariable(&KF_RACECAR_CHECK_KICK, "Checking", "Racecar kick strength");
    RegisterVariable(&KF_MAX_PLAYER_SPEED_FOR_TRAFFIC_JAMS_MPH, "Traffic Jams", "Slow driving speed");
    SetStep(&KF_MAX_PLAYER_SPEED_FOR_TRAFFIC_JAMS_MPH, 0.5f);
    RegisterVariable(&KF_MAX_PLAYER_DRIVING_SLOW_TIME_FOR_TRAFFIC_JAM, "Traffic Jams", "Max slow driving time");
    SetStep(&KF_MAX_PLAYER_DRIVING_SLOW_TIME_FOR_TRAFFIC_JAM, 0.5f);
    RegisterVariable(&KF_MAX_TIME_SINCE_HULL_CHANGE_FOR_TRAFFIC_JAM, "Traffic Jams", "Max time in one hull");
    SetStep(&KF_MAX_TIME_SINCE_HULL_CHANGE_FOR_TRAFFIC_JAM, 0.5f);
    RegisterVariable(&mpModule->mfTimeSincePlayerWasDrivingQuickly,
                     "Traffic Jams", "Player slow driving time");
    SetReadOnly(&mpModule->mfTimeSincePlayerWasDrivingQuickly, true);
    RegisterVariable(&mpModule->mfTimeSincePlayerHullChange,
                     "Traffic Jams", "Player in same hull time");
    SetReadOnly(&mpModule->mfTimeSincePlayerHullChange, true);
    RegisterVariable(&mpModule->mbDEBUGEnablePressureSystem,
                     "Traffic Jams", "Enable pressure system");

    SetStep(&KF_CHECK_SIDE_RAM_MIN_STRENGTH, 0.01f);
    SetStep(&KF_CHECK_SIDE_RAM_PROPORTION, 0.05f);
    SetStep(&KF_MIN_STRENGTH_STAT_FOR_TRAFFIC_CHECK, 0.05f);
    SetStep(&KF_AFTER_CHECK_FIRST_RAM_MIN_STRENGTH, 0.05f);
    SetStep(&KF_AFTER_CHECK_FIRST_RAM_MAX_STRENGTH, 0.05f);
    SetStep(&KF_AFTER_SLAM_FIRST_RAM_MIN_STRENGTH, 0.05f);
    SetStep(&KF_AFTER_SLAM_FIRST_RAM_MAX_STRENGTH, 0.05f);
    SetStep(&KF_AFTER_CHECK_FIRST_RAM_DECAY, 0.05f);
    SetStep(&KF_AFTER_CHECK_MIN_SWERVE_TIME, 0.1f);
    SetStep(&KF_AFTER_CHECK_MAX_SWERVE_TIME, 0.1f);
    SetStep(&KF_AFTER_CHECK_FLIPOUT_RAM_SPIN_MIN_STRENGTH, 0.01f);
    SetStep(&KF_AFTER_CHECK_FLIPOUT_RAM_SPIN_MAX_STRENGTH, 0.01f);
    SetStep(&KF_AFTER_CHECK_FLIPOUT_RAM_FLIP_MIN_STRENGTH, 0.01f);
    SetStep(&KF_AFTER_CHECK_FLIPOUT_RAM_FLIP_MAX_STRENGTH, 0.01f);

    RegisterVariable(&mfRenderCullDistance, "DRAWING", "Cull distance");
    SetStep(&mfRenderCullDistance, 20.0f);
    RegisterVariable(&mbDrawSegments, "DRAWING", "Render Segments");
    RegisterVariable(&mbDrawSections, "DRAWING", "Render Sections");
    RegisterVariable(&mbDrawSectionCurves, "DRAWING", "Render Section Curves");
    RegisterVariable(&mbDrawSplitters, "DRAWING", "Render Splitters");
    RegisterVariable(&mbDrawNeighbours, "DRAWING", "Render Neighbours");
    RegisterVariable(&mbDrawJunctions, "DRAWING", "Render Junctions");
    RegisterVariable(&mbDrawStopLines, "DRAWING", "Render Stop Lines");
    RegisterVariable(&mbDrawStartLines, "DRAWING", "Render Start Grids");
    RegisterVariable(&mbDrawParams, "DRAWING", "Render Params");
    RegisterVariable(&mbDrawLerpedParams, "DRAWING", "Render lerped param positions");
    RegisterVariable(&mbDrawParamBehaviours, "DRAWING", "Render param behaviours");
    RegisterVariable(&mbDrawParamSlowData, "DRAWING", "Render param slow data");
    RegisterVariable(&mpModule->mFuzzyBehaviours.mbDEBUGRenderParamScores,
                     "DRAWING", "Render param fuzzy scores");
    RegisterVariable(&mbDrawParamTrails, "DRAWING", "Render param trails");
    RegisterVariable(&mbDrawVehicles, "DRAWING", "Render Vehicles");
    RegisterVariable(&mbDrawNonCollidableVehicles, "DRAWING", "Render non-collidable vehicles");
    RegisterVariable(&mbDrawCollidableVehicles, "DRAWING", "Render collidable vehicles");
    RegisterVariable(&mbDrawPhysicalVehicleState, "DRAWING", "Render phys vehicle state");
    RegisterVariable(&mbDrawVehicleManoeuvres, "DRAWING", "Render vehicle manoeuvres");
    RegisterVariable(&mpModule->mbDEBUGDontRenderMeshes, "DRAWING", "Hide Vehicle Meshes");
    RegisterVariable(&mbDrawParamVehicleLinks, "DRAWING", "Render Param-Vehicle Links");
    RegisterVariable(&mbDrawParamParamLinks, "DRAWING", "Render Param-Param Links");

    RegisterVariable(&mbDrawVehicleIds, "DRAWING 2", "Show Vehicle IDs");
    RegisterVariable(&mbDrawNearestVehicleId, "DRAWING 2", "Show Nearest Vehicle ID");
    RegisterVariable(&mbDrawAllKillZones, "DRAWING 2", "Render ALL kill zones");
    RegisterVariable(&mbDrawRecentKillZones, "DRAWING 2", "Render recent kill zones");
    RegisterVariable(&mbDrawActiveHulls, "DRAWING 2", "Draw active hulls");
    RegisterVariable(&mbDrawPlayerHullId, "DRAWING 2", "Draw player hull id");
    RegisterVariable(&miHullToDrawFor, "DRAWING 2", "Hull to draw for (-1 is all)");
    SetRange(&miHullToDrawFor, -1, mpModule->mpData->muNumHulls);
    RegisterVariable(&mbDrawFrontArticPoints, "DRAWING 2", "Draw front artic points");
    RegisterVariable(&mbDrawRearArticPoints, "DRAWING 2", "Draw rear artic points");
    RegisterVariable(&mbDrawAxles, "DRAWING 2", "Draw axles");
    RegisterVariable(&mbDrawHorns, "DRAWING 2", "Draw horns");
    RegisterVariable(&mbDrawAvoidance, "DRAWING 2", "Draw AI Avoidance");
    RegisterVariable(&mbDrawAvoidanceAllShit, "DRAWING 2", "Draw AI Avoidance BrainPain");
    RegisterVariable(&mbDrawPressure, "DRAWING 2", "Draw Pressure Stats");
    RegisterVariable(&mpModule->mbDEBUGShowtimeStuff, "DRAWING 2", "Showtime Stuff");
    RegisterVariable(&mpModule->mbDEBUGRenderContacts, "DRAWING 2", "Contact Points");
    RegisterVariable(&mbDrawStuckDetection, "DRAWING 2", "Render Stuck detection");

    RegisterVariable(&mbUseCameraPosition, "Use camera position");
    RegisterVariable(&mpModule->mbDEBUGStopTrafficMoving, "Stop traffic moving");
    RegisterVariable(&mpModule->mbDEBUGAllowAnarchy, "", "Allow ANARCHY!");
    RegisterVariable(&mpModule->mfDEBUGDistanceForAnarchy, "", "Distance for ANARCHY!");
    SetRange(&mpModule->mfDEBUGDistanceForAnarchy, 1.0f, 1000.0f);
    SetStep(&mpModule->mfDEBUGDistanceForAnarchy, 5.0f);
    RegisterVariable(&mpModule->mfSpeedMultiplier, "", "Global speed multiplier");
    SetRange(&mpModule->mfSpeedMultiplier, 0.0f, 50.0f);
    SetStep(&mpModule->mfSpeedMultiplier, 0.05f);
    RegisterVariable(&mpModule->mfDEBUGTrafficLightTimeMultiplier,
                     "", "Global traffic light time multiplier");
    SetRange(&mpModule->mfDEBUGTrafficLightTimeMultiplier, 0.0f, 50.0f);
    SetStep(&mpModule->mfDEBUGTrafficLightTimeMultiplier, 0.05f);
    RegisterVariable(&mpModule->mfGameModeDensityScale, "Game mode density scale");
    SetRange(&mpModule->mfGameModeDensityScale, 0.0f, 16.0f);
    SetStep(&mpModule->mfGameModeDensityScale, 0.05f);
    RegisterVariable(&mpModule->mfTrafficAmountScale, "FINAL density scale");
    SetReadOnly(&mpModule->mfTrafficAmountScale, true);
    RegisterVariable(&mpModule->miBigVehicleAmount, "Big vehicle amount");
    SetRange(&mpModule->miBigVehicleAmount, 0, 100);
    SetStep(&mpModule->miBigVehicleAmount, 10);
    RegisterVariable(&mpModule->miDEBUGOverrideVehicleToSpawn, "", "Vehicle to spawn");

    // X360 call 0x82763178 receives this+0x38 again, not the vehicle type selector
    // registered immediately before it. Preserve that original range binding.
    SetRange(&miHullToDrawFor, -1, mpModule->mpData->muNumVehicleTypes);
    RegisterVariable(&muDummyVehicleName, "", macOverrideVehicleName);
    SetReadOnly(&muDummyVehicleName, true);
    RegisterVariable(&mpModule->miDEBUGFlowtypeOverride, "", "Flowtype override");
    SetRange(&mpModule->miDEBUGFlowtypeOverride, -1,
             static_cast<s32>(mpModule->mpData->muNumFlowTypes) - 1);
    RegisterVariable(&mbDrawVehicleSwervingDebug, "", "Show vehicle swerving debug");

    RegisterVariable(&mpModule->mbDEBUGEnableKillzones, "KillZones", "Enable Killzones");
    RegisterVariable(&muKillZoneToFire, "KillZones", "KillZone to fire");
    SetRange(&muKillZoneToFire, 0u, static_cast<u32>(mpModule->mpData->muNumKillZones) - 1u);
    RegisterFunction(&DebugComponent::FireKillZone, this, "KillZones", "Fire KillZone!");

    RegisterVariable(&mpModule->mbDEBUGWorstCase, "Performance", "Running Worst Case");
    RegisterVariable(&mpModule->muNumUpdateVehiclesJobs, "Performance", "# UpdateVehicles jobs");
    SetRange(&mpModule->muNumUpdateVehiclesJobs, 1u, 4u);
    RegisterVariable(&mpModule->mbDEBUGRenderSpecialPerfmons,
                     "Performance", "Render special perfmons");
    RegisterVariable(&mpModule->mbDEBUGEnableAvoidance, "Enable Avoidance");
    RegisterVariable(&mpModule->mbDEBUGTestSympCrash, "Test Sympathetic Crashing");
    RegisterVariable(&mpModule->mbDEBUGFakeShowtime, "Fake Showtime");
    RegisterFunction(&DebugComponent::OnKillNearPlayer, this, "Kill traffic near player");
    RegisterFunction(&DebugComponent::ReloadBehaviourData, this, "Reload Behaviour Data");

    RegisterVariable(&mpModule->mfCrashSliderCrashScoreFactor, "Crash Control", "Overall Slider");
    SetRange(&mpModule->mfCrashSliderCrashScoreFactor, 0.0f, 50.0f);
    SetStep(&mpModule->mfCrashSliderCrashScoreFactor, 0.1f);
    RegisterVariable(&mpModule->mfCrashSliderCrashScoreDecay, "Crash Control", "Crash score Decay Slider");
    SetRange(&mpModule->mfCrashSliderCrashScoreDecay, 0.0f, 1.0f);
    SetStep(&mpModule->mfCrashSliderCrashScoreDecay, 0.1f);
    RegisterVariable(&mpModule->mfCrashSliderCrashScore, "Crash Control", "Crash score");
    SetReadOnly(&mpModule->mfCrashSliderCrashScore, true);
    RegisterVariable(&mpModule->mfCrashSliderFinalValue, "Crash Control", "Final value");
    SetReadOnly(&mpModule->mfCrashSliderFinalValue, true);
    RegisterVariable(&mpModule->mfPlayerIdleTime, "Crash Control", "Player Idle Time");
    SetReadOnly(&mpModule->mfPlayerIdleTime, true);
    RegisterVariable(&mpModule->mfShowtimeTimer, "Crash Control", "Showtime Timer");
    SetReadOnly(&mpModule->mfShowtimeTimer, true);
    RegisterVariable(&mpModule->mfShowtimeTimeNextCrashSpike,
                     "Crash Control", "Showtime Next Spike");
    SetReadOnly(&mpModule->mfShowtimeTimeNextCrashSpike, true);
    RegisterVariable(&mpModule->mfShowtimeMisBounceTimer,
                     "Crash Control", "Showtime Mis Bounce Time");
    SetReadOnly(&mpModule->mfShowtimeMisBounceTimer, true);

    RegisterVariable(&mbDrawJunctionFUPDetection, "Junction FUP Detection", "Draw Detection");
    RegisterVariable(&mpModule->mfJunctionFUP, "Junction FUP Detection", "Junction FUP");
    SetReadOnly(&mpModule->mfJunctionFUP, true);
    RegisterVariable(&mpModule->mbDEBUGOverrideJunctionFUP,
                     "Junction FUP Detection", "Fake it!");
    RegisterVariable(&mpModule->mbDEBUGPickVehicleFromCamera, "Picking", "Enable Picking");
    RegisterFunction(&DebugComponent::OnPickVehicle, this, "Picking", "Pick vehicle");
    RegisterVariable(&mpModule->mbDEBUGPick_StopVehicle, "Picking", "Stop vehicle");
    RegisterVariable(&mpModule->mbDEBUGPick_DontStopForPickedVehicle,
                     "Picking", "Others - Dont stop for vehicle");
}

// @0x827584F0. Refresh the four menu counters and the displayed spawn-vehicle asset name.
void DebugComponent::UpdateStats()
{
    miNumPurgatoryParams = static_cast<s32>(mpModule->maPurgatoryList.GetLength());
    miNumFreeParams = static_cast<s32>(mpModule->mFreeParams.GetLength());
    miNumActiveParams = static_cast<s32>(KU_MAX_PARAMS) - miNumFreeParams - miNumPurgatoryParams;
    miNumActiveHulls = static_cast<s32>(mpModule->mActiveHulls.GetLength());

    if (mpModule->miDEBUGOverrideVehicleToSpawn == -1)
    {
        CgsCore::StrCpy(macOverrideVehicleName, sizeof(macOverrideVehicleName), "DEFAULT");
    }
    else
    {
        // DWARF (_compile/BrnTrafficUnity2.cpp UpdateStats): BrnTrafficDebugComponent.cpp:897 uint32_t
        // luAssetId, :898 CgsID lVehicleId.
        const u32 luAssetId = mpModule->mpData->mpaVehicleTypes[mpModule->miDEBUGOverrideVehicleToSpawn].muAssetId;
        const CgsID lVehicleId = mpModule->mpData->mpaVehicleAssets[luAssetId].GetVehicleId();
        CgsIDUnCompress(lVehicleId, macOverrideVehicleName);
    }
}

// ARTIST 0x8274FF38. DWARF BrnTrafficDebugComponent.cpp:913 (assert line 915, the baked unity path 0x820C14E0);
// the cull test is rwmath's MagnitudeSquared and `operator<(VecFloat, const float&)` (vec_float_operation_inline.h:638
// is listed as inlined), `bool` through the record-form vcmpgtfp.
bool DebugComponent::ShouldObjectBeCulled(const Vector3 lPos,
                                         CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(lpDisplay, "lpDisplay", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 915);
    if (rw::math::vpu::MagnitudeSquared(lPos - lpDisplay->GetCameraPosition())
        < mfRenderCullDistance * mfRenderCullDistance)
    {
        return false;
    }
    return true;
}

// @0x82750000. The first-left and last-right rung endpoints are tested through
// the now named Section/LaneRung types; a zero-rung section keeps the original
// unsigned underflow behavior and receives no invented guard.
bool DebugComponent::ShouldSectionBeCulled(const Section* lpSection, const Hull* lpHull,
                                           CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    // Assert lines 938..940 of the unity member (ARTIST 0x82750034 / 0x82750058 / 0x8275007C); DWARF
    // BrnTrafficDebugComponent.cpp:942 lpRung0, :948 lpRung1.
    CGS_ASSERT_AT(lpSection, "lpSection", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 938);
    CGS_ASSERT_AT(lpHull, "lpHull", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 939);
    CGS_ASSERT_AT(lpDisplay, "lpDisplay", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 940);
    const LaneRung* lpRung0 = &lpHull->mpaRungs[lpSection->muRungOffset];
    if (!ShouldObjectBeCulled(lpRung0->maPoints[0], lpDisplay))
    {
        return false;
    }
    const LaneRung* lpRung1 = &lpHull->mpaRungs[lpSection->muRungOffset + lpSection->muNumRungs - 1];
    // ARTIST 0x827500F8 normalises the second call's bool result (clrlwi / cntlzw / xori), as a compare
    // against false does; a plain `return` of the call leaves it unnormalised.
    return ShouldObjectBeCulled(lpRung1->maPoints[1], lpDisplay) != false;
}

// ARTIST 0x82758670. Unlike the following wrappers, this ignores miHullToDrawFor.
void DebugComponent::DrawSegments(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 968);

    for (u32 luHull = 0; luHull < mpModule->mActiveHulls.GetLength(); ++luHull)
    {
        const Hull* lpHull = mpModule->GetHull(mpModule->mActiveHulls[luHull]);

        for (u32 luSection = 0; luSection < lpHull->muNumSections; ++luSection)
        {
            const Section* lpSection = &lpHull->mpaSections[luSection];
            if (ShouldSectionBeCulled(lpSection, lpHull, lpDisplay))
            {
                continue;
            }

            for (u32 luRung = 0; luRung + 1 < lpSection->muNumRungs; ++luRung)
            {
                const LaneRung* lpRung0 = &lpHull->mpaRungs[lpSection->muRungOffset + luRung];
                const LaneRung* lpRung1 = &lpHull->mpaRungs[lpSection->muRungOffset + luRung + 1];
                lpDisplay->DrawQuad(lpRung0->maPoints[0], lpRung0->maPoints[1],
                                    lpRung1->maPoints[1], lpRung1->maPoints[0], KU_SEGMENT_COLOUR);
            }
        }
    }
}

// ARTIST 0x82760B68.
void DebugComponent::DrawSections(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 1012);
    // DWARF: the loop block's local is uint32_t luHull, through Set::operator[] / GetLength; ARTIST
    // tests miHullToDrawFor == -1 first (bne to the single-hull call at the end).
    if (miHullToDrawFor == -1)
    {
        for (u32 luHull = 0; luHull < mpModule->mActiveHulls.GetLength(); ++luHull)
        {
            DrawSectionsInHull(mpModule->mActiveHulls[luHull], lpDisplay);
        }
    }
    else
    {
        DrawSectionsInHull(miHullToDrawFor, lpDisplay);
    }
}

// ARTIST 0x82760C98.
void DebugComponent::DrawSectionCurves(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule, "mpModule", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 1040);
    CGS_ASSERT_AT(lpDisplay, "lpDisplay", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 1041);
    // DWARF: the loop block's local is uint32_t luHull, through Set::operator[] / GetLength; ARTIST
    // tests miHullToDrawFor == -1 first (bne to the single-hull call at the end).
    if (miHullToDrawFor == -1)
    {
        for (u32 luHull = 0; luHull < mpModule->mActiveHulls.GetLength(); ++luHull)
        {
            DrawSectionCurvesInHull(mpModule->mActiveHulls[luHull], lpDisplay);
        }
    }
    else
    {
        DrawSectionCurvesInHull(miHullToDrawFor, lpDisplay);
    }
}

// ARTIST 0x82758888.
void DebugComponent::DrawSectionsInHull(s32 liHull, CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    const Hull* lpHull = mpModule->GetHull(liHull);
    Vector3 lStart;
    Vector3 lEnd;
    const Vector3 lBias(0.0f, 0.1f, 0.0f); // ARTIST 0x82001CC0 / 0x82004014
    for (u32 luSection = 0; luSection < lpHull->muNumSections; ++luSection)
    {
        const Section* lpSection = &lpHull->mpaSections[luSection];
        if (ShouldSectionBeCulled(lpSection, lpHull, lpDisplay))
            continue;
        for (u32 luRung = 0; luRung + 1 < lpSection->muNumRungs; ++luRung)
        {
            const LaneRung* lpStartRung = &lpHull->mpaRungs[lpSection->muRungOffset + luRung];
            const LaneRung* lpEndRung = &lpHull->mpaRungs[lpSection->muRungOffset + luRung + 1];
            lStart = lpStartRung->maPoints[0] + lBias;
            lEnd = lpEndRung->maPoints[0] + lBias;
            lpDisplay->DrawLine(lStart, lEnd, KU_SECTION_COLOUR);
            lEnd = lpEndRung->maPoints[1] + lBias;
            lStart = lpStartRung->maPoints[1] + lBias;
            lpDisplay->DrawLine(lStart, lEnd, KU_SECTION_COLOUR);
        }
        const LaneRung* lpRung0 = &lpHull->mpaRungs[lpSection->muRungOffset];
        const LaneRung* lpRung1 = &lpHull->mpaRungs[lpSection->muRungOffset + lpSection->muNumRungs - 1];
        lStart = lpRung0->maPoints[0] + lBias;
        lEnd = lpRung0->maPoints[1] + lBias;
        lpDisplay->DrawLine(lStart, lEnd, KU_SECTION_COLOUR);
        lStart = lpRung1->maPoints[0] + lBias;
        lEnd = lpRung1->maPoints[1] + lBias;
        lpDisplay->DrawLine(lStart, lEnd, KU_SECTION_COLOUR);
    }
}

// ARTIST 0x82758A18.
void DebugComponent::DrawSectionCurvesInHull(s32 liHull, CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    Vector3 lStart;
    Vector3 lEnd;
    Vector3 lDir;

    const Hull* lpHull = mpModule->GetHull(liHull);
    CGS_ASSERT_AT(lpHull, "lpHull", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 1132);

    for (u32 luSection = 0; luSection < lpHull->muNumSections; ++luSection)
    {
        const Section* lpSection = &lpHull->mpaSections[luSection];
        if (ShouldSectionBeCulled(lpSection, lpHull, lpDisplay))
        {
            continue;
        }

        for (f32 lfParam = 0.0f; lfParam + KF_SECTION_CURVE_PARAM_TESS < static_cast<f32>(lpSection->GetNumSegments());
             lfParam += KF_SECTION_CURVE_PARAM_TESS)
        {
            lpSection->CalcPositionAtParameter(lpHull->mpaRungs, lfParam, static_cast<u32>(lfParam), lStart);
            lpSection->CalcPositionAtParameter(lpHull->mpaRungs, lfParam + KF_SECTION_CURVE_PARAM_TESS,
                                               static_cast<u32>(lfParam + KF_SECTION_CURVE_PARAM_TESS), lEnd);

            lStart.Y() += 0.2f;
            lEnd.Y() += 0.2f;
            lpDisplay->DrawLine(lStart, lEnd, KU_SECTION_CURVE_COLOUR);

            lpSection->CalcDirectionAtParameter(lpHull->mpaRungs, lfParam, static_cast<u32>(lfParam), lDir);
            lEnd = lStart + lDir * 0.5f;
            lpDisplay->DrawLine(lStart, lEnd, rw::RGBA(80, 150, 255, 255));
        }
    }
}

// ARTIST 0x82758CC0. Neighbours remain in the same hull; each entry's rung
// mapping selects the two lane midpoints at the start of the shared interval.
void DebugComponent::DrawNeighbours(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 1174);

    for (u32 luHull = 0; luHull < mpModule->mActiveHulls.GetLength(); ++luHull)
    {
        const Hull* lpHull = mpModule->GetHull(mpModule->mActiveHulls[luHull]);

        for (u32 luSection = 0; luSection < lpHull->muNumSections; ++luSection)
        {
            const Section* lpSection = &lpHull->mpaSections[luSection];
            if (ShouldSectionBeCulled(lpSection, lpHull, lpDisplay))
            {
                continue;
            }

            u32 luSide;
            u32 luNeighbourCount = lpSection->muLeftNeighbourCount;
            const Neighbour* lpNeighbour = &lpHull->mpaNeighbourData[lpSection->muNeighbourOffset];
            VecFloat lArrowDir = -1.5f;
            Vector3 lBias(0.0f, 0.2f, 0.0f);
            rw::RGBA lColour(200, 0, 0, 255);
            for (luSide = 0; luSide < 2; ++luSide)
            {
                for (u32 luNeighbour = 0; luNeighbour < luNeighbourCount; ++luNeighbour)
                {
                    const LaneRung* lpRung0 = &lpHull->mpaRungs[lpSection->muRungOffset + lpNeighbour->muOurStartRung];
                    const Section* lpThem = &lpHull->mpaSections[lpNeighbour->muSection];
                    const LaneRung* lpTheirRung0 = &lpHull->mpaRungs[lpThem->muRungOffset + lpNeighbour->muTheirStartRung];

                    const Vector3 lOurPoint = lpRung0->GetCentrePos() + lpRung0->GetRightVector() * lArrowDir + lBias;
                    const Vector3 lTheirPoint = lpTheirRung0->GetCentrePos() + lpTheirRung0->GetRightVector() * -lArrowDir + lBias;

                    DrawArrow(lOurPoint, lTheirPoint, lColour, lpDisplay);

                    ++lpNeighbour;
                }

                luNeighbourCount = lpSection->muRightNeighbourCount;
                lArrowDir = -lArrowDir;
                lBias.Y() += 0.05f;
                lColour = rw::RGBA(0, 200, 0, 255);
            }
        }
    }
}

// ARTIST 0x82760DF0.
void DebugComponent::DrawJunctions(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 1240);
    // DWARF: the loop block's local is uint32_t luHull, through Set::operator[] / GetLength; ARTIST
    // tests miHullToDrawFor == -1 first (bne to the single-hull call at the end).
    if (miHullToDrawFor == -1)
    {
        for (u32 luHull = 0; luHull < mpModule->mActiveHulls.GetLength(); ++luHull)
        {
            DrawJunctionsInHull(mpModule->mActiveHulls[luHull], lpDisplay);
        }
    }
    else
    {
        DrawJunctionsInHull(miHullToDrawFor, lpDisplay);
    }
}

// ARTIST 0x82759068.
void DebugComponent::DrawJunctionsInHull(s32 liHull, CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    u32 luJunction;
    const JunctionLogicBox* lpJunction;
    Matrix44Affine lTransform;
    const Hull* lpHull = mpModule->GetHull(liHull);
    char lacBuffer[1024];

    const Vector3 lJunctionHalfSize(1.0f, 1.0f, 1.0f);
    const Vector3 lJunctionOffset(0.0f, 4.0f, 0.0f);
    const Vector3 lTextOffset(0.0f, 2.0f, 0.0f);
    const rw::RGBA KU_LOGIC_BOX_COLOUR(80, 80, 150, 255);

    for (luJunction = 0; luJunction < lpHull->muNumJunctions; ++luJunction)
    {
        lpJunction = &lpHull->mpaJunctions[luJunction];
        if (!ShouldObjectBeCulled(lpJunction->GetPosition(), lpDisplay))
        {
            lTransform.SetIdentity();
            lTransform.SetW(lpJunction->GetPosition() + lJunctionOffset);

            lpDisplay->DrawBox(-lJunctionHalfSize, lJunctionHalfSize, lTransform, KU_LOGIC_BOX_COLOUR);

            CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "Event Junction ID: %u", lpJunction->GetEventJunctionID());
            lpDisplay->DrawText(lTransform.GetW() + lTextOffset, lacBuffer, 16.0f, KU_LOGIC_BOX_COLOUR);
        }
    }
}

// ARTIST 0x827636A8.
void DebugComponent::DrawStopLines(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 1344);
    // DWARF: the loop block's local is uint32_t luHull, through Set::operator[] / GetLength; ARTIST
    // tests miHullToDrawFor == -1 first (bne to the single-hull call at the end).
    if (miHullToDrawFor == -1)
    {
        for (u32 luHull = 0; luHull < mpModule->mActiveHulls.GetLength(); ++luHull)
        {
            DrawStopLinesInHull(mpModule->mActiveHulls[luHull], lpDisplay);
        }
    }
    else
    {
        DrawStopLinesInHull(miHullToDrawFor, lpDisplay);
    }
}

// ARTIST 0x827592B0. This also ignores the inspected-hull selector.
void DebugComponent::DrawStartLines(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 1372);
    const Vector3 lBias(0.0f, 0.1f, 0.0f);

    for (u32 luHull = 0; luHull < mpModule->mActiveHulls.GetLength(); ++luHull)
    {
        const Hull* lpHull = mpModule->GetHull(mpModule->mActiveHulls[luHull]);

        // The loop's bound is muNumLightTriggers (lbz 0xE at 0x8275945C), not the start-data count.
        for (u32 luTrigger = 0; luTrigger < lpHull->muNumLightTriggers; ++luTrigger)
        {
            const LightTriggerStartData* lpTrigger = &lpHull->mpaLightTriggerStartData[luTrigger];
            if (lpTrigger->GetNumStartPositions() == 0)
            {
                continue;
            }

            if (ShouldObjectBeCulled(lpTrigger->GetStartPosition(0), lpDisplay))
            {
                continue;
            }

            for (u32 luStartPos = 0; luStartPos < lpTrigger->GetNumStartPositions(); ++luStartPos)
            {
                DrawArrow(lpTrigger->GetStartPosition(luStartPos) + lBias,
                          lpTrigger->GetStartPosition(luStartPos) + lpTrigger->GetStartDirection(luStartPos) * 0.5f + lBias,
                          rw::RGBA(200, 30, 200, 255), lpDisplay);
            }
        }
    }
}

// Every stop line of every section in the hull, red or green by its light, culled by its
// start point and drawn slightly above the road.
void DebugComponent::DrawStopLinesInHull(s32 liHull, CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    const Hull* lpHull = mpModule->GetHull(liHull);
    const HullRuntime* lpHullRuntime = mpModule->GetHullRuntime(liHull);

    for (u32 luSection = 0; luSection < lpHull->muNumSections; ++luSection)
    {
        const Section* lpSection = &lpHull->mpaSections[luSection];

        for (u32 luStopLine = 0; luStopLine < lpSection->muNumStopLines; ++luStopLine)
        {
            Vector3 lLeftPos;
            Vector3 lRightPos;
            rw::RGBA lColour;
            if (lpHullRuntime->IsStoplineRed(lpSection->muStopLineOffset + luStopLine))
            {
                lColour = K_STOPLINE_STOP_COLOUR;
            }
            else
            {
                lColour = K_STOPLINE_GO_COLOUR;
            }

            GetStopLinePosition(static_cast<u16>(liHull), static_cast<u8>(luSection),
                                static_cast<u8>(luStopLine), lLeftPos, lRightPos);

            if (!ShouldObjectBeCulled(lLeftPos, lpDisplay))
            {
                lLeftPos.Y() += 0.05f;
                lRightPos.Y() += 0.05f;
                lpDisplay->DrawLine(lLeftPos, lRightPos, lColour);
            }
        }
    }
}

// ARTIST export hole 0x827595A0. r4=hull, r5=section, r6=local stop index.
// Locals are DWARF BrnTrafficDebugComponent.cpp:1477..1484. The fraction is the float lane of a VecFloat floor
// (__vrfim, 0x827596B4..0x827596D4), and it reaches the two interpolations through a VecFloat -> float round
// trip (0x827596DC..0x827596FC: stvx / lfs / stfs), each then re-splatted from memory (lvewx + vspltw).
void DebugComponent::GetStopLinePosition(u16 luHullId, u8 luSectionId, u8 luStopLineId,
                                       Vector3& lSide1, Vector3& lSide2) const
{
    const Hull* lpHull = mpModule->GetHull(luHullId);
    const Section* lpSection = &lpHull->mpaSections[luSectionId];
    const StopLine* lpStopLine = lpHull->GetStopLine(lpSection->muStopLineOffset + luStopLineId);
    const f32 lfParameter = StopLine::ConvertToFloat(lpStopLine->GetParameterAlongSection());
    const u32 luSegment = static_cast<u32>(lfParameter);
    CGS_ASSERT_AT(luSegment + 1 < lpSection->muNumRungs, "( luSegment + 1 ) < lpSection->muNumRungs", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 1493);
    const f32 lfSegmentParameter = VecFloat(lfParameter - static_cast<f32>(VecFloat(__vrfim(VecFloat(lfParameter).mV))));
    const LaneRung* lpStartRung = &lpHull->mpaRungs[lpSection->muRungOffset + luSegment];
    const LaneRung* lpEndRung = &lpHull->mpaRungs[lpSection->muRungOffset + luSegment + 1];
    lSide1 = rw::math::vpu::Lerp(lpStartRung->maPoints[0], lpEndRung->maPoints[0], lfSegmentParameter);
    lSide2 = rw::math::vpu::Lerp(lpStartRung->maPoints[1], lpEndRung->maPoints[1], lfSegmentParameter);
}

// ARTIST 0x82759738. The side-exit gate and x/y/z lift are original.
void DebugComponent::DrawSplitters(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 1514);

    const Vector3 lBias(0.0f, 0.3f, 0.2f);
    const LaneRung* lpEndRung;
    const LaneRung* lpPreEndRung;
    Vector3 lLastSegmentPos;
    const Hull* lpNextHull;
    const Section* lpNextSection;
    Vector3 lNextSegmentPos;

    for (u32 luHull = 0; luHull < mpModule->mActiveHulls.GetLength(); ++luHull)
    {
        const Hull* lpHull = mpModule->GetHull(mpModule->mActiveHulls[luHull]);

        for (u32 luSection = 0; luSection < lpHull->muNumSections; ++luSection)
        {
            const Section* lpSection = &lpHull->mpaSections[luSection];
            if (ShouldSectionBeCulled(lpSection, lpHull, lpDisplay))
            {
                continue;
            }

            if (lpSection->mauForwardSections[1] == KU_INVALID_SECTION && lpSection->mauForwardSections[2] == KU_INVALID_SECTION)
            {
                continue;
            }

            lpEndRung = &lpHull->mpaRungs[lpSection->muRungOffset + lpSection->muNumRungs - 1];
            lpPreEndRung = &lpHull->mpaRungs[lpSection->muRungOffset + lpSection->muNumRungs - 2];
            lpDisplay->DrawLine(lpEndRung->maPoints[0], lpEndRung->maPoints[1], KU_SPLITTER_COLOUR);

            lLastSegmentPos = (lpEndRung->GetCentrePos() + lpPreEndRung->GetCentrePos()) * 0.5f;

            if (lpSection->mauForwardSections[1] != KU_INVALID_SECTION)
            {
                lpNextHull = mpModule->GetHull(lpSection->mauForwardHulls[1]);
                lpNextSection = lpNextHull->GetSection(lpSection->mauForwardSections[1]);
                // The two rung pointers serve again (PS3 :1565, :1566).
                lpEndRung = &lpNextHull->mpaRungs[lpNextSection->muRungOffset];
                lpPreEndRung = &lpNextHull->mpaRungs[lpNextSection->muRungOffset + 1];
                lNextSegmentPos = (lpEndRung->GetCentrePos() + lpPreEndRung->GetCentrePos()) * 0.5f;
                lpDisplay->DrawArrow(lLastSegmentPos + lBias, lNextSegmentPos + lBias, rw::RGBA(255, 0, 0, 255));
            }

            if (lpSection->mauForwardSections[0] != KU_INVALID_SECTION)
            {
                lpNextHull = mpModule->GetHull(lpSection->mauForwardHulls[0]);
                lpNextSection = lpNextHull->GetSection(lpSection->mauForwardSections[0]);
                // The two rung pointers serve again (PS3 :1565, :1566).
                lpEndRung = &lpNextHull->mpaRungs[lpNextSection->muRungOffset];
                lpPreEndRung = &lpNextHull->mpaRungs[lpNextSection->muRungOffset + 1];
                lNextSegmentPos = (lpEndRung->GetCentrePos() + lpPreEndRung->GetCentrePos()) * 0.5f;
                lpDisplay->DrawArrow(lLastSegmentPos + lBias, lNextSegmentPos + lBias, rw::RGBA(255, 255, 255, 255));
            }

            if (lpSection->mauForwardSections[2] != KU_INVALID_SECTION)
            {
                lpNextHull = mpModule->GetHull(lpSection->mauForwardHulls[2]);
                lpNextSection = lpNextHull->GetSection(lpSection->mauForwardSections[2]);
                // The two rung pointers serve again (PS3 :1565, :1566).
                lpEndRung = &lpNextHull->mpaRungs[lpNextSection->muRungOffset];
                lpPreEndRung = &lpNextHull->mpaRungs[lpNextSection->muRungOffset + 1];
                lNextSegmentPos = (lpEndRung->GetCentrePos() + lpPreEndRung->GetCentrePos()) * 0.5f;
                lpDisplay->DrawArrow(lLastSegmentPos + lBias, lNextSegmentPos + lBias, rw::RGBA(0, 255, 0, 255));
            }
        }
    }
}

// ARTIST 0x82754328.
void DebugComponent::DrawParams(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 1598);
    const Vector3 lInf(-KF_PARAM_DEBUG_SIZE, -KF_PARAM_DEBUG_SIZE, -KF_PARAM_DEBUG_SIZE); // ARTIST 0x82020A80
    const Vector3 lSup(KF_PARAM_DEBUG_SIZE, KF_PARAM_DEBUG_SIZE, KF_PARAM_DEBUG_SIZE);    // ARTIST 0x820C0F40
    for (u32 luParam = 0; luParam < KU_MAX_PARAMS; ++luParam)
    {
        const Param* lpParam = mpModule->GetParam(luParam);
        if (!lpParam->IsAlive())
            continue;
        const Vector3 lPos = mpModule->GetDeterministicParamPos(luParam);
        if (ShouldObjectBeCulled(lPos, lpDisplay))
            continue;
        lpDisplay->DrawSolidBox(lInf + lPos, lSup + lPos, KU_PARAM_COLOUR);
        const Vector3 lStart = lPos + Vector3(0.0f, 0.1f, 0.0f); // ARTIST 0x82004014
        const Vector3 lEnd = lStart + mpModule->GetParamTransform(luParam)->GetDirection() * rw::math::vpu::GetVecFloat_Two();
        DrawArrow(lStart, lEnd, KU_PARAM_COLOUR, lpDisplay);
    }
}

// ARTIST 0x82754550.
void DebugComponent::DrawLerpedParams(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 1635);
    const Vector3 lInf(-0.25f, -0.25f, -0.25f); // ARTIST 0x8200D56C
    const Vector3 lSup(0.25f, 0.25f, 0.25f); // ARTIST 0x82003F40
    for (u32 luParam = 0; luParam < KU_MAX_PARAMS; ++luParam)
    {
        const Param* lpParam = mpModule->GetParam(luParam);
        if (lpParam->IsAlive())
        {
            const Vector3 lPos = mpModule->GetParamTransform(luParam)->GetLerpedPos();
            if (!ShouldObjectBeCulled(lPos, lpDisplay))
                lpDisplay->DrawSolidBox(lInf + lPos, lSup + lPos, rw::RGBA(70, 130, 180, 255)); // ARTIST 0x827546B0/0x827546C0
        }
    }
}

// ARTIST 0x82759D68.
void DebugComponent::DrawParamBehaviours(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 1669);

    const Vector3 lInf(-KF_PARAM_DEBUG_SIZE, -KF_PARAM_DEBUG_SIZE, -KF_PARAM_DEBUG_SIZE);
    const Vector3 lSup(KF_PARAM_DEBUG_SIZE, KF_PARAM_DEBUG_SIZE, KF_PARAM_DEBUG_SIZE);

    for (u32 luParam = 0; luParam < KU_MAX_PARAMS; ++luParam)
    {
        const Param* lpParam = &mpModule->maParams[luParam];
        if (lpParam->IsAlive())
        {
            Vector3 lPos = mpModule->GetDeterministicParamPos(luParam);
            lPos.Y() += 2.0f;
            if (ShouldObjectBeCulled(lPos, lpDisplay))
            {
                continue;
            }

            rw::RGBA lColour;
            switch (lpParam->miBehaviour)
            {
            case Param::KI_BEHAVIOUR_NORMAL:
                lColour = rw::RGBA(0, 200, 0, 255);
                break;

            case 4:
                lColour = rw::RGBA(200, 0, 0, 255);
                break;

            case Param::KI_BEHAVIOUR_STOPPING_FOR_OBSTRUCTION:
                lColour = rw::RGBA(100, 30, 30, 255);
                break;

            case Param::KI_BEHAVIOUR_DRIVING_AROUND_OBSTRUCTION:
                lColour = rw::RGBA(200, 30, 200, 255);
                break;

            case Param::KI_BEHAVIOUR_FOLLOWING_RACE_CAR:
                lColour = rw::RGBA(0, 100, 200, 255);
                break;

            case 5:
                lColour = rw::RGBA(30, 30, 200, 255);
                break;

            case Param::KI_BEHAVIOUR_SLOWING_FOR_CRASH:
                lColour = rw::RGBA(200, 200, 0, 255);
                break;

            default:
                lColour = rw::RGBA(200, 200, 200, 255);
                break;
            }

            lpDisplay->DrawSolidBox(lInf + lPos, lSup + lPos, lColour);

            if (lpParam->miBehaviour == 5 && mpModule->maParamNeedToSlowData[luParam].muParamInFront != KU_INVALID_PARAM)
            {
                Vector3 lVehicleAheadPos = mpModule->GetParamTransform(mpModule->maParamNeedToSlowData[luParam].muParamInFront)->GetDeterministicPos();
                lVehicleAheadPos.Y() += 2.0f;
                DrawArrow(lPos, lVehicleAheadPos, lColour, lpDisplay);
            }

            if (lpParam->mfStopDist < 1000.0f)
            {
                const Vector3 lStart = lPos - rw::math::vpu::GetVector3_YAxis();
                const Vector3 lEnd = lStart + lpParam->mfStopDist * mpModule->GetParamTransform(luParam)->GetDirection();
                lpDisplay->DrawLine(lStart, lEnd, rw::RGBA(50, 50, 130, 255));
            }
        }
    }
}

// ARTIST 0x8275A0F8.
void DebugComponent::DrawParamSlowData(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 1775);

    for (u32 luParam = 0; luParam < KU_MAX_PARAMS; ++luParam)
    {
        const Param* lpParam = &mpModule->maParams[luParam];
        if (lpParam->IsAlive())
        {
            Vector3 lPos = mpModule->GetDeterministicParamPos(luParam);
            lPos.Y() += 2.0f;
            if (ShouldObjectBeCulled(lPos, lpDisplay))
            {
                continue;
            }

            if (mpModule->maParamNeedToSlowData[luParam].muParamInFront != KU_INVALID_PARAM)
            {
                Vector3 lVehicleAheadPos = mpModule->GetParamTransform(mpModule->maParamNeedToSlowData[luParam].muParamInFront)->GetDeterministicPos();
                lVehicleAheadPos.Y() += 2.0f;
                DrawArrow(lPos, lVehicleAheadPos, rw::RGBA(180, 40, 150, 255), lpDisplay);
            }

            if (lpParam->mfStopDist < 1000.0f)
            {
                const Vector3 lStart = lPos - rw::math::vpu::GetVector3_YAxis();
                const Vector3 lEnd = lStart + lpParam->mfStopDist * mpModule->GetParamTransform(luParam)->GetDirection();
                lpDisplay->DrawLine(lStart, lEnd, rw::RGBA(50, 50, 130, 255));
            }
        }
    }
}

// ARTIST 0x8275A390. No validity filter is inserted into the six-entry history walk.
void DebugComponent::DrawParamTrails(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 1821);

    for (u32 luParam = 0; luParam < KU_MAX_PARAMS; ++luParam)
    {
        const Param* lpParam = &mpModule->maParams[luParam];
        if (lpParam->IsAlive())
        {
            const Vector3 lPos = mpModule->GetDeterministicParamPos(luParam);
            if (ShouldObjectBeCulled(lPos, lpDisplay))
            {
                continue;
            }

            for (u32 luEntry = 0; luEntry < KU_PARAM_NUM_SEGMENTS_TO_REMEMBER; ++luEntry)
            {
                u32 luHull;
                u32 luSegment;
                lpParam->GetHistoryEntry(luEntry, &luSegment, &luHull);

                const Hull* lpHull = mpModule->GetHull(luHull);
                const LaneRung* lpRung0 = &lpHull->mpaRungs[luSegment];
                const LaneRung* lpRung1 = &lpHull->mpaRungs[luSegment + 1];
                lpDisplay->DrawQuad(lpRung0->maPoints[0], lpRung0->maPoints[1],
                                    lpRung1->maPoints[1], lpRung1->maPoints[0], KU_SEGMENT_COLOUR);
            }
        }
    }
}

// ARTIST 0x8275A538.
void DebugComponent::DrawVehicles(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 1868);

    const rw::RGBA lauColours[4] =
    {
        KU_VEHICLE_COLOUR_CAR,
        KU_VEHICLE_COLOUR_VAN,
        KU_VEHICLE_COLOUR_BUS,
        KU_VEHICLE_COLOUR_TRAIN,
    };
    Matrix44Affine lMatrix;

    for (u32 luVehicle = 0; luVehicle < KU_MAX_TOTAL_TRAFFIC; ++luVehicle)
    {
        const Vehicle* lpVehicle = &mpModule->maVehicles[luVehicle];
        if (lpVehicle->IsAlive())
        {
            lMatrix = mpModule->GetVehicleTransform(luVehicle);
            if (!ShouldObjectBeCulled(lMatrix.GetW(), lpDisplay))
            {
                const VehicleTypeData* lpVehicleType = &mpModule->mpData->mpaVehicleTypes[lpVehicle->muVehicleType];
                const VehicleTypeRuntime* lpVehicleTypeRuntime = &mpModule->maVehicleTypeRuntime[lpVehicle->muVehicleType];

                const Vector3 lInf = lpVehicleTypeRuntime->GetBBoxOffset() - lpVehicleTypeRuntime->GetBBoxHalfSize();
                const Vector3 lSup = lpVehicleTypeRuntime->GetBBoxOffset() + lpVehicleTypeRuntime->GetBBoxHalfSize();
                const rw::RGBA luCol = lauColours[lpVehicleType->muVehicleClass];
                if (mbDrawParams)
                {
                    lpDisplay->DrawBox(lInf, lSup, lMatrix, luCol);
                }
                else
                {
                    lpDisplay->DrawSolidBox(lInf, lSup, lMatrix, luCol);
                }
            }
        }
    }
}

// ARTIST 0x8275A6F0. Noncollidable vehicles always use a wireframe box.
void DebugComponent::DrawNonCollidableVehicles(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 1922);

    const rw::RGBA lauColours[4] =
    {
        KU_VEHICLE_COLOUR_CAR,
        KU_VEHICLE_COLOUR_VAN,
        KU_VEHICLE_COLOUR_BUS,
        KU_VEHICLE_COLOUR_TRAIN,
    };
    Matrix44Affine lMatrix;

    for (u32 luVehicle = 0; luVehicle < KU_MAX_TOTAL_TRAFFIC; ++luVehicle)
    {
        const Vehicle* lpVehicle = &mpModule->maVehicles[luVehicle];
        if (lpVehicle->IsAlive() && !lpVehicle->IsCollidable())
        {
            lMatrix = mpModule->GetVehicleTransform(luVehicle);
            if (!ShouldObjectBeCulled(lMatrix.GetW(), lpDisplay))
            {
                const VehicleTypeData* lpVehicleType = &mpModule->mpData->mpaVehicleTypes[lpVehicle->muVehicleType];
                const VehicleTypeRuntime* lpVehicleTypeRuntime = &mpModule->maVehicleTypeRuntime[lpVehicle->muVehicleType];

                const Vector3 lInf = lpVehicleTypeRuntime->GetBBoxOffset() - lpVehicleTypeRuntime->GetBBoxHalfSize();
                const Vector3 lSup = lpVehicleTypeRuntime->GetBBoxOffset() + lpVehicleTypeRuntime->GetBBoxHalfSize();
                const rw::RGBA luCol = lauColours[lpVehicleType->muVehicleClass];
                lpDisplay->DrawBox(lInf, lSup, lMatrix, luCol);
            }
        }
    }
}

// ARTIST 0x8275A870.
void DebugComponent::DrawCollidableVehicles(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 1967);

    const rw::RGBA lauColours[4] =
    {
        KU_VEHICLE_COLOUR_CAR,
        KU_VEHICLE_COLOUR_VAN,
        KU_VEHICLE_COLOUR_BUS,
        KU_VEHICLE_COLOUR_TRAIN,
    };
    Matrix44Affine lMatrix;

    for (u32 luVehicle = 0; luVehicle < KU_MAX_TOTAL_TRAFFIC; ++luVehicle)
    {
        const Vehicle* lpVehicle = &mpModule->maVehicles[luVehicle];
        if (lpVehicle->IsAlive() && lpVehicle->IsCollidable())
        {
            lMatrix = mpModule->GetVehicleTransform(luVehicle);
            if (!ShouldObjectBeCulled(lMatrix.GetW(), lpDisplay))
            {
                const VehicleTypeData* lpVehicleType = &mpModule->mpData->mpaVehicleTypes[lpVehicle->muVehicleType];
                const VehicleTypeRuntime* lpVehicleTypeRuntime = &mpModule->maVehicleTypeRuntime[lpVehicle->muVehicleType];

                const Vector3 lInf = lpVehicleTypeRuntime->GetBBoxOffset() - lpVehicleTypeRuntime->GetBBoxHalfSize();
                const Vector3 lSup = lpVehicleTypeRuntime->GetBBoxOffset() + lpVehicleTypeRuntime->GetBBoxHalfSize();
                const rw::RGBA luCol = lauColours[lpVehicleType->muVehicleClass];
                if (mbDrawParams)
                {
                    lpDisplay->DrawBox(lInf, lSup, lMatrix, luCol);
                }
                else
                {
                    lpDisplay->DrawSolidBox(lInf, lSup, lMatrix, luCol);
                }
            }
        }
    }
}

// ARTIST 0x8275AA08. The marker advances after every tested state, even when
// no box is drawn; the deformation/fatal label consumes one additional row.
void DebugComponent::DrawPhysicalVehicleState(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2020);

    Matrix44Affine lMatrix;

    const VecFloat lfBoxSize = 0.15f;
    const Vector3 lYStep = rw::math::vpu::GetVector3_YAxis() * lfBoxSize * 2.5f;
    const Vector3 lInf(-lfBoxSize, -lfBoxSize, -lfBoxSize);
    const Vector3 lSup(lfBoxSize, lfBoxSize, lfBoxSize);

    for (u32 luVehicle = 0; luVehicle < KU_MAX_TOTAL_TRAFFIC; ++luVehicle)
    {
        const Vehicle* lpVehicle = &mpModule->maVehicles[luVehicle];
        if (lpVehicle->IsAlive() && lpVehicle->IsPhysical())
        {
            lMatrix = mpModule->GetVehicleTransform(luVehicle);
            if (!ShouldObjectBeCulled(lMatrix.GetW(), lpDisplay))
            {
                lMatrix.GetW() += Vector3(0.0f, 2.0f, 0.0f);

                const TrafficPhysicsInfo* lpPhysicsInfo = mpModule->GetTrafficPhysicsInfoForVehicle(luVehicle);
                if (lpPhysicsInfo->mbIsDeforming || lpPhysicsInfo->mbIsFatallyCrashing)
                {
                    char lacBuf[128];
                    CgsCore::StrCpy(lacBuf, sizeof(lacBuf), "    ");
                    if (lpPhysicsInfo->mbIsDeforming)
                    {
                        lacBuf[0] = 'D';
                    }
                    if (lpPhysicsInfo->mbIsFatallyCrashing)
                    {
                        lacBuf[2] = 'F';
                    }
                    if (lpPhysicsInfo->mfTimeNotDriving > 0.0f)
                    {
                        sprintf(lacBuf + 4, "%.1f", lpPhysicsInfo->mfTimeNotDriving);
                    }
                    lpDisplay->DrawText(lMatrix.GetW(), lacBuf, 16.0f);
                    lMatrix.GetW() += lYStep;
                }

                if (lpVehicle->IsCrashing())
                {
                    lpDisplay->DrawSolidBox(lInf, lSup, lMatrix, rw::RGBA(255, 0, 0, 255));
                }
                lMatrix.GetW() += lYStep;

                if (lpVehicle->IsSympatheticallyCrashing())
                {
                    lpDisplay->DrawSolidBox(lInf, lSup, lMatrix, rw::RGBA(200, 200, 0, 255));
                }
                lMatrix.GetW() += lYStep;

                if (lpVehicle->IsExtremeSwerving())
                {
                    lpDisplay->DrawSolidBox(lInf, lSup, lMatrix, rw::RGBA(200, 0, 200, 255));
                }
                lMatrix.GetW() += lYStep;

                if (lpVehicle->GetCurrentManoeuvre() == Vehicle::E_MANOEUVRE_EXTREME_SWERVE)
                {
                    lpDisplay->DrawSolidBox(lInf, lSup, lMatrix, rw::RGBA(100, 0, 100, 255));
                }
                lMatrix.GetW() += lYStep;

                if (lpVehicle->IsRecoveringFromSlam())
                {
                    lpDisplay->DrawSolidBox(lInf, lSup, lMatrix, rw::RGBA(0, 200, 200, 255));
                }
                lMatrix.GetW() += lYStep;

                if (lpVehicle->IsBeingChecked())
                {
                    lpDisplay->DrawSolidBox(lInf, lSup, lMatrix, rw::RGBA(100, 200, 100, 255));
                }
                lMatrix.GetW() += lYStep;

                if (lpVehicle->IsNormalPhysical())
                {
                    lpDisplay->DrawSolidBox(lInf, lSup, lMatrix, rw::RGBA(0, 0, 0, 255));
                }
                lMatrix.GetW() += lYStep;
            }
        }
    }
}

// ARTIST 0x8275AEC0. This overlay intentionally has no distance cull.
void DebugComponent::DrawStuckDetection(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2129);

    Matrix44Affine lMatrix;

    const VecFloat lfBoxSize = 0.15f;

    for (u32 luVehicle = 0; luVehicle < KU_MAX_TOTAL_TRAFFIC; ++luVehicle)
    {
        const Vehicle* lpVehicle = &mpModule->maVehicles[luVehicle];
        if (lpVehicle->IsAlive() && lpVehicle->IsPhysical())
        {
            const TrafficPhysicsInfo* lpPhysicsInfo = mpModule->GetTrafficPhysicsInfoForVehicle(luVehicle);

            const VehicleTypeRuntime* lpVehicleTypeRuntime = mpModule->GetVehicleTypeRuntime(lpVehicle->GetVehicleType());
            CGS_ASSERT_AT(lpVehicleTypeRuntime, "lpVehicleTypeRuntime", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2149);

            lMatrix = mpModule->GetVehicleTransform(luVehicle);

            Vector3 lVehiclePos = lMatrix.GetW();

            Vector3 lBoxHalfSize = lpVehicleTypeRuntime->GetBBoxHalfSize();
            Vector3 lContactInf;
            Vector3 lContactSup;
            Vector3 lOrigPos = lVehiclePos + Vector3(0.0f, 1.0f, 0.0f);

            lContactInf.Set(-lBoxHalfSize.X(), -lfBoxSize, -lfBoxSize);
            lContactSup.Set(lBoxHalfSize.X(), lfBoxSize, lfBoxSize);

            if ((lpPhysicsInfo->muContactSideFlags & TrafficPhysicsInfo::E_CONTACT_SIDE_FRONT) != 0)
            {
                lMatrix.SetW(lOrigPos + lMatrix.GetZ() * lBoxHalfSize.Z());
                lpDisplay->DrawSolidBox(lContactInf, lContactSup, lMatrix, rw::RGBA(255, 0, 0, 255));
            }

            if ((lpPhysicsInfo->muContactSideFlags & TrafficPhysicsInfo::E_CONTACT_SIDE_BACK) != 0)
            {
                lMatrix.SetW(lOrigPos - lMatrix.GetZ() * lBoxHalfSize.Z());
                lpDisplay->DrawSolidBox(lContactInf, lContactSup, lMatrix, rw::RGBA(255, 0, 0, 255));
            }

            // THE TEXT IS OURS, that something stood here is not: DWARF has this function as the unit's first user of the unary minus on a z lane, of
            // which nothing is left, and the PS3's lines :2176 to :2185 have no code. The boxes of the two sides, which nobody draws, fit both.
            lContactInf.Set(-lfBoxSize, -lfBoxSize, -lBoxHalfSize.Z());
            lContactSup.Set(lfBoxSize, lfBoxSize, lBoxHalfSize.Z());

            Vector3 lBase = lVehiclePos + Vector3(0.0f, 2.5f, 0.0f);
            static const Vector2 K_FRONT_OFFSET_POS(-0.8f, 0.4f);
            static const Vector2 K_BACK_OFFSET_POS(0.8f, 0.4f);
            static const f32 KF_BAR_WIDTH = 0.3f;     // both read again for each call: 0x8275B274, 0x8275B2A0
            static const f32 KF_BAR_HEIGHT = 2.0f;
            static const rw::RGBA K_BAR_SCALE_COL(0, 255, 0, 255);
            static const rw::RGBA K_MARKER_COL(255, 0, 0, 200);

            RenderVerticalMeter(lpDisplay, lBase, K_FRONT_OFFSET_POS, KF_BAR_WIDTH, KF_BAR_HEIGHT,
                                K_BAR_SCALE_COL, K_MARKER_COL, 6.0f, lpPhysicsInfo->mfStuckTimeFront);

            RenderVerticalMeter(lpDisplay, lBase, K_BACK_OFFSET_POS, KF_BAR_WIDTH, KF_BAR_HEIGHT,
                                K_BAR_SCALE_COL, K_MARKER_COL, 6.0f, lpPhysicsInfo->mfStuckTimeBack);
        }
    }
}

// ARTIST 0x82754700. The stream receives signed phases and a truncated float timer.
void DebugComponent::DrawVehicleManoeuvres(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2220);

    Vector3 lPos;
    char lacBuf[4096];
    CgsDev::StrStream lStream(lacBuf, sizeof(lacBuf));

    for (u32 luVehicle = 0; luVehicle < KU_MAX_TOTAL_TRAFFIC; ++luVehicle)
    {
        const Vehicle* lpVehicle = &mpModule->maVehicles[luVehicle];
        if (lpVehicle->IsAlive() && lpVehicle->IsPhysical())
        {
            lPos = mpModule->GetVehicleTransform(luVehicle).GetW();
            if (ShouldObjectBeCulled(lPos, lpDisplay))
            {
                continue;
            }

            switch (lpVehicle->GetCurrentManoeuvre())
            {
            case Vehicle::E_MANOEUVRE_EXTREME_SWERVE:
                lStream << "Extreme Swerve";
                break;
            case Vehicle::E_MANOEUVRE_3_POINT_TURN:
                lStream << "3-Point Turn / " << static_cast<s8>(lpVehicle->GetCurrentManoeuvrePhase());
                break;
            case Vehicle::E_MANOEUVRE_GIVE_UP:
                lStream << "Given Up / " << static_cast<s8>(lpVehicle->GetCurrentManoeuvrePhase());
                break;
            case Vehicle::E_MANOEUVRE_STUCK_REVERSE:
                lStream << "Stuck - Reverse [ " << static_cast<s8>(lpVehicle->GetCurrentManoeuvrePhase()) << " ]";
                break;
            default:
                continue;
            }

            lStream << " T: " << static_cast<s32>(lpVehicle->GetManoeuvreTime());

            lpDisplay->DrawText(lPos + Vector3(0.0f, 2.0f, 0.0f), lStream.GetBuffer(), 16.0f, rw::RGBA(100, 100, 170, 255));

            lStream.Reset();
        }
    }
}

// ARTIST 0x82754998. The link starts at the FRONT AXLE, not the vehicle transform.
void DebugComponent::DrawParamVehicleLinks(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2284);
    for (u32 luParam = 0; luParam < KU_MAX_PARAMS; ++luParam)
    {
        const Param* lpParam = &mpModule->maParams[luParam];
        const Vehicle* lpVehicle = &mpModule->maVehicles[luParam];
        if (!lpParam->IsAlive() || !lpVehicle->IsAlive())
            continue;
        const VehicleAxles* lpAxles = mpModule->GetVehicleAxles(luParam);
        const Vector3 lParamPos = mpModule->GetDeterministicParamPos(luParam);
        if (!ShouldObjectBeCulled(lParamPos, lpDisplay))
            lpDisplay->DrawLine(lpAxles->mFrontAxle.mPosAndWheelRadius.GetVector3(), lParamPos, KU_PARAM_VEHICLE_LINK_COLOUR);
    }
}

// ARTIST 0x82754B08.
void DebugComponent::DrawParamParamLinks(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2321);
    const Vector3 lVerticalOffset(0.0f, 1.0f, 0.0f);
    for (u32 luParam = 0; luParam < KU_MAX_PARAMS; ++luParam)
    {
        const Param* lpParam = &mpModule->maParams[luParam];
        if (!lpParam->IsAlive())
            continue;
        if (ShouldObjectBeCulled(mpModule->GetDeterministicParamPos(luParam), lpDisplay))
            continue;
        const ParamListNode* lpNode = &mpModule->maParamListNodes[luParam];
        const u32 luNextParam = lpNode->muNextParam;
        const u32 luPrevParam = lpNode->muPrevParam;
        if (luNextParam != 0xFFFFu)
        {
            const Vector3 lStart = mpModule->GetDeterministicParamPos(luParam) + lVerticalOffset;
            const Vector3 lEnd = mpModule->GetDeterministicParamPos(luNextParam) + lVerticalOffset;
            DrawOffsetArrow(lStart, lEnd, KF_PARAM_LINK_OFFSET, KU_PARAM_PARAM_LINK_FWD_COLOUR, lpDisplay);
        }
        if (luPrevParam != 0xFFFFu)
        {
            const Vector3 lStart = mpModule->GetDeterministicParamPos(luParam) + lVerticalOffset;
            const Vector3 lEnd = mpModule->GetDeterministicParamPos(luPrevParam) + lVerticalOffset;
            DrawOffsetArrow(lStart, lEnd, KF_PARAM_LINK_OFFSET, KU_PARAM_PARAM_LINK_BACK_COLOUR, lpDisplay);
        }
    }
}

// ARTIST 0x82750110: nearest live vehicle to the renderer camera, independent of cull range.
void DebugComponent::DrawNearestVehicleId(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2368);
    const Vector3 lCamera = lpDisplay->GetCameraPosition();
    f32 lfNearestSquared = 3.402823466e38f; // 8204F664 = FLT_MAX
    u32 luNearest = KU_INVALID_VEHICLE;
    Vector3 lNearestPosition(0.0f, 0.0f, 0.0f);
    for (u32 luVehicle = 0; luVehicle < KU_MAX_TOTAL_TRAFFIC; ++luVehicle)
    {
        const Vehicle* lpVehicle = mpModule->GetVehicle(luVehicle);
        if (!lpVehicle->IsAlive())
            continue;
        const Matrix44Affine lMatrix = mpModule->GetVehicleTransform(luVehicle);
        const Vector3 lVehiclePos = lMatrix.Pos();
        const f32 lfDistSq = rw::math::vpu::MagnitudeSquared(lCamera - lVehiclePos);
        if (lfDistSq < lfNearestSquared)
        {
            luNearest = luVehicle;
            lfNearestSquared = lfDistSq;
            lNearestPosition = lVehiclePos;
        }
    }
    if (luNearest != KU_INVALID_VEHICLE)
    {
        char lacBuffer[128];
        CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "ID: %u", luNearest);
        const Vector3 lTextPos = lNearestPosition + Vector3(0.0f, 3.0f, 0.0f); // ARTIST 0x82004270
        lpDisplay->DrawText(lTextPos, lacBuffer, 16.0f); // 16.0f: ARTIST 0x82004000
    }
}

// ARTIST 0x827502F8: fixed inclusive 30-unit radius, not mfRenderCullDistance.
void DebugComponent::DrawVehicleIds(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2419);
    const Vector3 lPlayerPos = lpDisplay->GetCameraPosition();
    const VecFloat lfRadiusSq(900.0f); // ARTIST 0x8200D5F8 (30 units squared)
    for (u32 luVehicle = 0; luVehicle < KU_MAX_TOTAL_TRAFFIC; ++luVehicle)
    {
        const Vehicle* lpVehicle = mpModule->GetVehicle(luVehicle);
        if (!lpVehicle->IsAlive())
            continue;
        const Matrix44Affine lMatrix = mpModule->GetVehicleTransform(luVehicle);
        const Vector3 lVehiclePos = lMatrix.Pos();
        const f32 lfDistSq = rw::math::vpu::MagnitudeSquared(lPlayerPos - lVehiclePos);
        if (lfRadiusSq >= lfDistSq)
        {
            char lacBuffer[128];
            CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "ID: %u", luVehicle);
            const Vector3 lTextPos = lVehiclePos + Vector3(0.0f, 3.0f, 0.0f); // ARTIST 0x82004270
            lpDisplay->DrawText(lTextPos, lacBuffer, 16.0f); // 16.0f: ARTIST 0x82004000
        }
    }
}

// ARTIST 0x8275B2E8. The grid uses numCells/numCellsX, not numCellsZ. The
// original divides by the stored dimensions without substituting fallback sizes.
void DebugComponent::DrawActiveHulls(CgsDev::Debug2DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2458);

    const u32 luNumCellsX = mpModule->mpData->mpPvs->muNumCells_X;
    const u32 luNumCellsZ = mpModule->mpData->mpPvs->muNumCells / luNumCellsX;

    const f32 lfCellSizeX = (KF_HULLMAP_RIGHT - KF_HULLMAP_LEFT) / static_cast<f32>(luNumCellsX);
    const f32 lfCellSizeZ = (KF_HULLMAP_BOTTOM - KF_HULLMAP_TOP) / static_cast<f32>(luNumCellsZ);

    u32 luActiveHull;
    const Vector2 lCellSize(lfCellSizeX, lfCellSizeZ);
    for (luActiveHull = 0; luActiveHull < mpModule->mActiveHulls.GetLength(); ++luActiveHull)
    {
        const u32 luHull = mpModule->mActiveHulls[luActiveHull];

        const u32 luIndexX = luHull % mpModule->mpData->mpPvs->muNumCells_X;
        const u32 luIndexZ = luHull / mpModule->mpData->mpPvs->muNumCells_X;

        const Vector2 lTopLeft(static_cast<f32>(luIndexX) * lfCellSizeX + KF_HULLMAP_LEFT,
                               static_cast<f32>(luIndexZ) * lfCellSizeZ + KF_HULLMAP_TOP);
        lpDisplay->DrawBox(lTopLeft, lCellSize, KU_HULLMAP_ACTIVE_COLOUR);
    }

    u32 luLine;
    Vector2 lLineStart(KF_HULLMAP_LEFT, KF_HULLMAP_TOP);
    Vector2 lLineEnd(KF_HULLMAP_LEFT, KF_HULLMAP_BOTTOM);
    const Vector2 lIncX(lfCellSizeX, 0.0f);
    for (luLine = 0; luLine <= luNumCellsX; ++luLine)
    {
        lpDisplay->DrawLine(lLineStart, lLineEnd, KU_HULLMAP_LINE_COLOUR);
        lLineStart += lIncX;
        lLineEnd += lIncX;
    }

    lLineStart.Set(KF_HULLMAP_LEFT, KF_HULLMAP_TOP);
    lLineEnd.Set(KF_HULLMAP_RIGHT, KF_HULLMAP_TOP);
    const Vector2 lIncZ(0.0f, lfCellSizeZ);
    for (luLine = 0; luLine <= luNumCellsZ; ++luLine)
    {
        lpDisplay->DrawLine(lLineStart, lLineEnd, KU_HULLMAP_LINE_COLOUR);
        lLineStart += lIncZ;
        lLineEnd += lIncZ;
    }
}

// ARTIST export hole 0x827610D0.
void DebugComponent::DrawAllKillZones(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    // DWARF :2515..:2517 declare the three locals at function scope, ahead of the assert on :2519
    // (li r5, 0x9d7 at 0x827610F8); ARTIST forms the zone pointer before it loads the id (0x82761154 /
    // 0x82761174).
    u32 luKillZone;                                                                   // :2515
    TrafficData::KillZoneId lId;                                                      // :2516
    const KillZone* lpKillZone;                                                       // :2517

    CGS_ASSERT_AT(mpModule, "mpModule", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2519);
    for (luKillZone = 0; luKillZone < mpModule->mpData->muNumKillZones; ++luKillZone)
    {
        lpKillZone = &mpModule->mpData->mpaKillZones[luKillZone];
        lId = mpModule->mpData->mpaKillZoneIds[luKillZone];
        DrawKillZone(lpKillZone, lId, lpDisplay);
    }
}

// ARTIST 0x827611A8.
void DebugComponent::DrawRecentKillZones(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule, "mpModule", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2545);
    for (u32 luZone = 0; luZone < mpModule->mDEBUGRecentlyFiredKillZones.GetLength(); ++luZone)
    {
        const u64 luId = mpModule->mDEBUGRecentlyFiredKillZones.GetItem(luZone).mKillZoneId;
        const KillZone* lpZone = mpModule->mpData->FindKillZone(luId);
        CGS_ASSERT_AT(lpZone != 0, "lpKillZone", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2551);
        DrawKillZone(lpZone, luId, lpDisplay);
    }
}

// ARTIST 0x8275B678. ABI: r3=this, r4=zone, r5=64-bit id, r6=renderer.
void DebugComponent::DrawKillZone(const KillZone* lpKillZone, u64 lId,
                                  CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    u32 luKillZoneRegion;
    const KillZoneRegion* lpRegion;
    const Hull* lpHull;
    const Section* lpSection;
    u32 luRung;
    const LaneRung* lpRung0;
    const LaneRung* lpRung1;
    const Vector3 lYOffset(0.0f, KF_KILLZONE_RENDER_HEIGHT, 0.0f);
    Vector3 lBase0;
    Vector3 lBase1;
    Vector3 lTop0;
    Vector3 lTop1;
    Vector3 lCentroid;
    bool lbAnySectionsOnScreen;
    f32 lfCentroidDivisor;
    char lacBuf[128];

    static const rw::RGBA K_KILLZONE_COLOUR(255, 100, 0, 50);
    static const rw::RGBA K_KILLZONE_EXTENSION_COLOUR(255, 30, 0, 50);
    // ARTIST loads 2.0f again for each use (0x8275BA94), which it does for a static constant of the function and not for a literal. DWARF lists
    // the two constants below and no third: this one's name and place are ours.
    static const f32 KF_CENTROID_POINTS_PER_RUNG = 2.0f;
    static const f32 KF_APPROX_MAX_VEHICLE_LENGTH = 18.0f; // 0x82009B9C, stored under the third guard bit (0x8275B738)
    static const f32 KF_EXTENSION_DISTANCE = KF_APPROX_MAX_VEHICLE_LENGTH;

    CGS_ASSERT_AT(lpKillZone, "lpKillZone", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2592);

    lCentroid.SetZero();
    lfCentroidDivisor = 0.0f;
    lbAnySectionsOnScreen = false;

    for (luKillZoneRegion = lpKillZone->GetOffset();
         luKillZoneRegion < lpKillZone->GetOffset() + lpKillZone->GetCount();
         ++luKillZoneRegion)
    {
        lpRegion = &mpModule->mpData->mpaKillZoneRegions[luKillZoneRegion];
        lpHull = mpModule->GetHull(lpRegion->GetHull());
        lpSection = lpHull->GetSection(lpRegion->GetSection());

        if (!ShouldSectionBeCulled(lpSection, lpHull, lpDisplay))
        {
            lbAnySectionsOnScreen = true;

            for (luRung = lpRegion->GetStartRung(); luRung < lpRegion->GetEndRung(); ++luRung)
            {
                lpRung0 = &lpHull->mpaRungs[lpSection->muRungOffset + luRung];
                lpRung1 = &lpHull->mpaRungs[lpSection->muRungOffset + luRung + 1];

                lBase0 = lpRung0->maPoints[0];
                lBase1 = lpRung1->maPoints[0];
                lTop0 = lBase0 + lYOffset;
                lTop1 = lBase1 + lYOffset;
                lpDisplay->DrawSolidQuad(lBase1, lTop1, lTop0, lBase0, K_KILLZONE_COLOUR);

                lBase0 = lpRung0->maPoints[1];
                lBase1 = lpRung1->maPoints[1];
                lTop0 = lBase0 + lYOffset;
                lTop1 = lBase1 + lYOffset;
                lpDisplay->DrawSolidQuad(lBase0, lTop0, lTop1, lBase1, K_KILLZONE_COLOUR);
            }

            lpRung0 = &lpHull->mpaRungs[lpSection->muRungOffset + lpRegion->GetStartRung()];
            lpRung1 = &lpHull->mpaRungs[lpSection->muRungOffset + lpRegion->GetStartRung() + 1];

            const Vector3 lEdge0 = rw::math::vpu::Normalize(lpRung1->maPoints[0] - lpRung0->maPoints[0]);
            const Vector3 lEdge1 = rw::math::vpu::Normalize(lpRung1->maPoints[1] - lpRung0->maPoints[1]);

            const Vector3 lExt0 = lpRung0->maPoints[0] - lEdge0 * KF_EXTENSION_DISTANCE;
            const Vector3 lExt1 = lpRung0->maPoints[1] - lEdge1 * KF_EXTENSION_DISTANCE;

            lBase0 = lpRung0->maPoints[0];
            lBase1 = lExt0;
            lTop0 = lBase0 + lYOffset;
            lTop1 = lBase1 + lYOffset;
            lpDisplay->DrawSolidQuad(lBase0, lTop0, lTop1, lBase1, K_KILLZONE_EXTENSION_COLOUR);

            lBase0 = lpRung0->maPoints[1];
            lBase1 = lExt1;
            lTop0 = lBase0 + lYOffset;
            lTop1 = lBase1 + lYOffset;
            lpDisplay->DrawSolidQuad(lBase0, lTop0, lTop1, lBase1, K_KILLZONE_EXTENSION_COLOUR);

            lBase0 = lExt0;
            lBase1 = lExt1;
            lTop0 = lBase0 + lYOffset;
            lTop1 = lBase1 + lYOffset;
            lpDisplay->DrawSolidQuad(lBase0, lTop0, lTop1, lBase1, K_KILLZONE_EXTENSION_COLOUR);

            lCentroid += lBase0;
            lCentroid += lTop0;
            lfCentroidDivisor += KF_CENTROID_POINTS_PER_RUNG;

            lpRung0 = &lpHull->mpaRungs[lpSection->muRungOffset + lpRegion->GetEndRung()];
            lBase0 = lpRung0->maPoints[1];
            lBase1 = lpRung0->maPoints[0];
            lTop0 = lBase0 + lYOffset;
            lTop1 = lBase1 + lYOffset;
            lpDisplay->DrawSolidQuad(lBase0, lTop0, lTop1, lBase1, K_KILLZONE_COLOUR);

            lCentroid += lBase0;
            lCentroid += lTop0;
            lfCentroidDivisor += KF_CENTROID_POINTS_PER_RUNG;
        }
    }

    if (lbAnySectionsOnScreen)
    {
        rw::core::stdc::ConvertI64ToA(static_cast<s64>(lId), lacBuf, 10);
        lCentroid *= 1.0f / lfCentroidDivisor;
        lpDisplay->DrawText(lCentroid, lacBuf, 16.0f);
    }
}

// @0x8275BB40 (the entry has no independent named export). The row range is the only
// original bounds metadata; the callback itself indexes the kill-zone id table directly.
void DebugComponent::FireKillZone(void* lpUserData)
{
    DebugComponent* const lpComponent = static_cast<DebugComponent*>(lpUserData);
    CGS_ASSERT_AT(lpComponent,
        "lpComponent", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2700 /* ARTIST 0x8275BB64 */);
    const u64 luKillZoneId = lpComponent->mpModule->mpData->mpaKillZoneIds[
        lpComponent->muKillZoneToFire];
    lpComponent->mpModule->FireKillZone(luKillZoneId);
}

// @0x82750508. The action copies the selected component type into the module's fire latch.
void DebugComponent::FireAirRam(void* lpUserData)
{
    DebugComponent* const lpComponent = static_cast<DebugComponent*>(lpUserData);
    CGS_ASSERT_AT(lpComponent,
        "lpComponent", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2719 /* ARTIST 0x8275052C */);
    lpComponent->mpModule->meDEBUGAirRamToFire = lpComponent->miAirRamTypeToFire;
}

// ARTIST 0x82754DA8: only the 400 standard-pool slots, and the unasserted other-half read.
void DebugComponent::DrawRearArticPoints(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    Matrix44Affine lVehicleTransform;
    Matrix44Affine lMatrix;
    u32 luVehicle;

    CGS_ASSERT_AT(lpDisplay, "lpDisplay", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2739);

    for (luVehicle = 0; luVehicle < KU_MAX_STANDARD_TRAFFIC; ++luVehicle)
    {
        const Vehicle* lpVehicle = &mpModule->maVehicles[luVehicle];
        if (lpVehicle->IsAlive() && lpVehicle->GetOtherHalfIndex() != KU_INVALID_VEHICLE)
        {
            lVehicleTransform = mpModule->GetVehicleTransform(luVehicle);
            if (!ShouldObjectBeCulled(lVehicleTransform.GetW(), lpDisplay))
            {
                const VehicleTypeRuntime* lpVehicleTypeRuntime = &mpModule->maVehicleTypeRuntime[lpVehicle->muVehicleType];
                const Vector3 lPos = lVehicleTransform.GetW() + lVehicleTransform.GetZ() * lpVehicleTypeRuntime->GetCabPivotDistance();
                lMatrix = lVehicleTransform;
                lMatrix.SetW(lPos + Vector3(0.0f, 0.2f, 0.0f));
                lpDisplay->DrawAxis(lMatrix);
            }
        }
    }
}

// ARTIST 0x82754F18. Original mixes trailer slot zero's type with transform pool slot zero.
void DebugComponent::DrawFrontArticPoints(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    Matrix44Affine lVehicleTransform;
    Matrix44Affine lMatrix;
    u32 luVehicle;

    CGS_ASSERT_AT(lpDisplay, "lpDisplay", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2787);

    for (luVehicle = 0; luVehicle < KU_MAX_TRAILER_TRAFFIC; ++luVehicle)
    {
        const Vehicle* lpVehicle = mpModule->GetTrailerVehicle(luVehicle);
        if (lpVehicle->IsAlive())
        {
            lVehicleTransform = mpModule->GetVehicleTransform(luVehicle);
            if (!ShouldObjectBeCulled(lVehicleTransform.GetW(), lpDisplay))
            {
                const VehicleTypeRuntime* lpVehicleTypeRuntime = &mpModule->maVehicleTypeRuntime[lpVehicle->muVehicleType];
                const Vector3 lPos = lVehicleTransform.GetW() + lVehicleTransform.GetZ() * lpVehicleTypeRuntime->GetTrailerPivotDistance();
                lMatrix = lVehicleTransform;
                lMatrix.SetW(lPos + Vector3(0.0f, 0.2f, 0.0f));
                lpDisplay->DrawAxis(lMatrix);
            }
        }
    }
}

// ARTIST 0x827612C8. maVehicleTransforms is read directly, not GetVehicleTransform.
void DebugComponent::DrawAxles(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    Matrix44Affine lVehicleTransform;
    u32 luVehicle;

    CGS_ASSERT_AT(lpDisplay, "lpDisplay", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2830);

    for (luVehicle = 0; luVehicle < KU_MAX_TOTAL_TRAFFIC; ++luVehicle)
    {
        const Vehicle* lpVehicle = mpModule->GetVehicle(luVehicle);
        if (lpVehicle->IsAlive())
        {
            const VehicleAxles* lpAxles = mpModule->GetVehicleAxles(luVehicle);
            lVehicleTransform = mpModule->GetVehicleTransform(luVehicle);
            if (!ShouldObjectBeCulled(lVehicleTransform.GetW(), lpDisplay))
            {
                if (lpVehicle->IsOfStandardSpecies())
                {
                    DrawAxle(&lpAxles->mFrontAxle, lpDisplay);
                }

                if (lpVehicle->IsOfStandardSpecies() || lpVehicle->IsOfTrailerSpecies())
                {
                    DrawAxle(&lpAxles->mBackAxle, lpDisplay);
                }

                if ((lpVehicle->muSpecies & 0x80) != 0)
                {
                    lpDisplay->DrawText(lVehicleTransform.GetW() + Vector3(0.0f, 2.0f, 0.0f), "P", 25.0f);
                }
            }
        }
    }
}

// ARTIST 0x8275BBC0. The original validates xyz by self-equality (NaN only).
void DebugComponent::DrawAxle(const Axle* lpAxle, CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(lpAxle, "lpAxle", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2876);

    const Vector3 lPos = lpAxle->mPosAndWheelRadius.GetVector3();
    if (rw::math::vpu::IsValid(lPos))
    {
        lpDisplay->DrawSolidSphere(lPos, 0.1f, rw::RGBA(128, 50, 50, 255));

        if (rw::math::vpu::IsValid(lpAxle->GetUp()))
        {
            rw::RGBA lCol;
            if (rw::math::vpu::IsSimilar(lpAxle->mUpAndDebug.GetPlus(), rw::math::vpu::GetVecFloat_Two()))
            {
                lCol = rw::RGBA(255, 255, 0, 255);
            }
            else if (rw::math::vpu::IsSimilar(lpAxle->mUpAndDebug.GetPlus(), rw::math::vpu::GetVecFloat_One()))
            {
                lCol = rw::RGBA(0, 255, 0, 255);
            }
            else
            {
                lCol = rw::RGBA(255, 0, 0, 255);
            }

            lpDisplay->DrawLine(lPos, lPos + lpAxle->GetUp() * 2.5f, lCol);
        }
    }
}

// ARTIST 0x82750570. Effects byte bit zero is the horn; no extra horn accessor assert.
void DebugComponent::DrawHorns(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    Matrix44Affine lVehicleTransform;
    u32 luVehicle;

    CGS_ASSERT_AT(lpDisplay, "lpDisplay", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 2922);

    for (luVehicle = 0; luVehicle < KU_MAX_TOTAL_TRAFFIC; ++luVehicle)
    {
        const Vehicle* lpVehicle = mpModule->GetVehicle(luVehicle);
        if (lpVehicle->IsAlive() && lpVehicle->IsHornOn())
        {
            lVehicleTransform = mpModule->GetVehicleTransform(luVehicle);
            if (!ShouldObjectBeCulled(lVehicleTransform.GetW(), lpDisplay))
            {
                lVehicleTransform.SetW(lVehicleTransform.GetW() + Vector3(0.0f, 2.5f, 0.0f));
                lpDisplay->DrawBox(Vector3(-0.5f, -0.5f, -0.5f), Vector3(0.5f, 0.5f, 0.5f), lVehicleTransform,
                                   rw::RGBA(255, 0, 0, 255));
            }
        }
    }
}

// ARTIST 0x8275BE28. The shipping body only draws cached collidables; the
// diagnostic avoidance-test count is the original constant zero.
void DebugComponent::DrawAvoidance(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CgsDev::DebugInterface lDebugInterface;
    CgsDev::DebugRender& lDebugRender = lDebugInterface.Get2dRender();
    char laBuffer[5120];
    CgsDev::StrStream lStream(laBuffer, sizeof(laBuffer));

    u32 luCachedIndex;         // DWARF :2959 and :2960: both outside the loops
    u32 luCachedStructIndex;
    u32 luCachedCount = 0;
    for (luCachedIndex = 0; luCachedIndex < mpModule->mCachedCollidableList.GetLength(); ++luCachedIndex)
    {
        const CollidableVehicleInfo4* lpInfo = &mpModule->mCachedCollidableList[luCachedIndex];
        for (luCachedStructIndex = 0; luCachedStructIndex < 4; ++luCachedStructIndex)
        {
            Vector3 lPosition;
            Vector3 lVelocity;
            lPosition.Set(lpInfo->mPosition_X[luCachedStructIndex],
                          lpInfo->mPosition_Y[luCachedStructIndex],
                          lpInfo->mPosition_Z[luCachedStructIndex]);
            lVelocity.Set(lpInfo->mLinearVelocity_X[luCachedStructIndex],
                          lpInfo->mLinearVelocity_Y[luCachedStructIndex],
                          lpInfo->mLinearVelocity_Z[luCachedStructIndex]);

            Vector3 lMaxFloatVec(mpModule->KF_MAX_FLOAT.GetVector());
            if (rw::math::vpu::IsSimilar(lPosition, lMaxFloatVec))
            {
                continue;
            }

            lPosition.Y() += 2.0f;

            Vector3 lHalfWidths(0.4f, 0.4f, 0.4f);
            Matrix44Affine lTransform;
            lTransform.SetIdentity();
            lTransform.SetW(lPosition);

            lpDisplay->DrawSolidBox(-lHalfWidths, lHalfWidths, lTransform, rw::RGBA(255, 255, 0, 100));
            lpDisplay->DrawArrow(lPosition, lPosition + lVelocity * 0.5f, rw::RGBA(255, 255, 0, 160));
            ++luCachedCount;
        }
    }

    lStream << "Cached Vehicle Count: " << luCachedCount << "\n";

    u32 luAvoidanceCount = 0;
    lStream << "Avoidance Test Count: " << luAvoidanceCount;

    DrawTextWithOffsets(lDebugRender, &lStream, 50.0f, 50.0f);
}

// ARTIST 0x8275C298: all 40 allocated records, ignoring the live count.
void DebugComponent::DrawFuzzyLogic(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 3120);

    f32 KF_BAR_WIDTH = 0.15f;    // DWARF :3122, not const; 0x82004E58
    f32 KF_BAR_HEIGHT = 1.0f;    // DWARF :3123, not const
    static const rw::RGBA lScaleColour(255, 255, 255, 180);

    for (u32 luIndex = 0; luIndex < 40; ++luIndex)
    {
        const DEBUG_VehicleFuzzyLogic* lpData = &mpModule->mpaDEBUGVehicleFuzzyLogic[luIndex];
        Vector2 lOffset(-0.90000004f /* 0x820C248C */, 0.1f);

        RenderVerticalMeter(lpDisplay, lpData->mRenderPosition, lOffset, KF_BAR_WIDTH, KF_BAR_HEIGHT,
                            lScaleColour, rw::RGBA(255, 80, 255, 255), 1.0f, lpData->mafParamOutputScores[0]);
        lOffset.X() += 0.3f;

        RenderVerticalMeter(lpDisplay, lpData->mRenderPosition, lOffset, KF_BAR_WIDTH, KF_BAR_HEIGHT,
                            lScaleColour, rw::RGBA(180, 80, 80, 255), 1.0f, lpData->mafParamOutputScores[1]);
        lOffset.X() += 0.3f;

        RenderVerticalMeter(lpDisplay, lpData->mRenderPosition, lOffset, KF_BAR_WIDTH, KF_BAR_HEIGHT,
                            lScaleColour, rw::RGBA(0, 180, 255, 255), 1.0f, lpData->mafParamOutputScores[2]);
        lOffset.X() += 0.3f;

        RenderVerticalMeter(lpDisplay, lpData->mRenderPosition, lOffset, KF_BAR_WIDTH, KF_BAR_HEIGHT,
                            lScaleColour, rw::RGBA(255, 0, 0, 255), 1.0f, lpData->mafParamOutputScores[3]);
        lOffset.X() += 0.3f;

        RenderVerticalMeter(lpDisplay, lpData->mRenderPosition, lOffset, KF_BAR_WIDTH, KF_BAR_HEIGHT,
                            lScaleColour, rw::RGBA(80, 80, 255, 255), 1.0f, lpData->mafParamOutputScores[4]);
        lOffset.X() += 0.3f;

        RenderVerticalMeter(lpDisplay, lpData->mRenderPosition, lOffset, KF_BAR_WIDTH, KF_BAR_HEIGHT,
                            lScaleColour, rw::RGBA(0, 255, 0, 255), 1.0f, lpData->mafParamOutputScores[5]);
    }
}

// ARTIST 0x82755058. The decompiler aliases renderer and vehicle registers;
// asm 82755288 reads Vehicle::mTargetPos, not the renderer's +0x70 bytes.
void DebugComponent::DrawVehicleSwervingDebugging(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 3175);

    Matrix44Affine lVehicleTransform;   // DWARF :3177. No build reads it.
    Vector3        lInf(-0.3f, -0.3f, -0.3f);
    Vector3        lSup(0.3f, 0.3f, 0.3f);
    Vector3        lYOffset;            // DWARF :3181. No build reads it.

    static const rw::RGBA K_VEHICLE_TARGETPOS_COLOUR_NOSWERVE(192, 192, 192, 255);
    static const rw::RGBA K_VEHICLE_TARGETPOS_COLOUR_NEUTRAL(200, 200, 255, 255);
    static const rw::RGBA K_VEHICLE_TARGETPOS_COLOUR_SWERVING(0, 84, 255, 255);
    static const rw::RGBA K_VEHICLE_TARGETPOS_COLOUR_WAITING(255, 0, 0, 255);
    static const rw::RGBA K_VEHICLE_PREDICTEDPOS_COLOUR(55, 184, 55, 255);

    for (u32 luVehicle = 0; luVehicle < KU_MAX_TOTAL_TRAFFIC; ++luVehicle)
    {
        const Vehicle* lpVehicle = &mpModule->maVehicles[luVehicle];
        if (lpVehicle->IsAlive())
        {
            if (ShouldObjectBeCulled(mpModule->GetVehicleTransform(luVehicle).GetW(), lpDisplay))
            {
                continue;
            }

            const Vector3 lPos = lpVehicle->mTargetPos;

            rw::RGBA lTargetCol;
            if (rw::math::fpu::IsZero(lpVehicle->GetSwerveAmount()))
            {
                lTargetCol = K_VEHICLE_TARGETPOS_COLOUR_NOSWERVE;
            }
            else if (lpVehicle->mfSwerveTime >= 0.0f)
            {
                rw::RGBA lSwerveCol = K_VEHICLE_TARGETPOS_COLOUR_SWERVING;
                if (lpVehicle->IsExtremeSwerving())
                {
                    lSwerveCol = rw::RGBA(180, 180, 0, 255);
                }
                lTargetCol = Lerp(K_VEHICLE_TARGETPOS_COLOUR_NEUTRAL, lSwerveCol, lpVehicle->mfSwerveTime / KF_VEHICLE_TIME_FOR_NEW_SWERVE);
            }
            else
            {
                lTargetCol = Lerp(K_VEHICLE_TARGETPOS_COLOUR_NEUTRAL, K_VEHICLE_TARGETPOS_COLOUR_WAITING,
                                  -lpVehicle->mfSwerveTime / KF_VEHICLE_MAX_CHANGE_SWERVE_DIRECTION_TIME);
            }

            lpDisplay->DrawSolidBox(lInf + lPos, lSup + lPos, lTargetCol);
        }
    }
}

// The occupancy of every section span in the hull the first race car is in, one line per
// span ("span : vehicles / budget  percent%"), the percentage being the integer quotient of
// vehicles over budget times 100 (1000 for a span with no budget).
void DebugComponent::DrawPressure(CgsDev::Debug3DImmediateRender* /*lpDisplay*/) const
{
    CgsDev::DebugInterface lDebugInterface;
    CgsDev::DebugRender& lDebugRender = lDebugInterface.Get2dRender();
    char laBuffer[5120];
    CgsDev::StrStream lStream(laBuffer, sizeof(laBuffer));

    if (mpModule->maaRaceCarHulls[0].GetLength() < 1)
    {
        return;
    }

    const u16 luPlayerHull = mpModule->maaRaceCarHulls[0][0];
    const Hull* lpPlayerHull = mpModule->GetHull(luPlayerHull);
    const HullRuntime* lpPlayerHullRuntime = mpModule->GetHullRuntimeSafe(luPlayerHull);
    if (lpPlayerHullRuntime == 0)
    {
        return;
    }

    lStream << "Hull : " << static_cast<s32>(luPlayerHull)
            << "\nSection Spans : " << static_cast<s32>(lpPlayerHull->muNumSectionSpans)
            << "\n--------------------------";
    DrawTextWithOffsets(lDebugRender, &lStream, 50.0f, 30.0f);
    s32 liItems = 0;
    lStream.Reset();

    const s32 KI_ITEMS_PER_PAGE = 40;
    f32 lfXOffset = 50.0f;
    f32 lfYOffset = 75.0f;
    for (u32 luSpanIndex = 0; luSpanIndex < lpPlayerHull->muNumSectionSpans; ++luSpanIndex)
    {
        if (liItems >= KI_ITEMS_PER_PAGE)
        {
            DrawTextWithOffsets(lDebugRender, &lStream, lfXOffset, lfYOffset);
            liItems = 0;
            lfXOffset += 100.0f;
        }

        const SectionSpan* lpSpan = lpPlayerHull->GetSectionSpan(luSpanIndex);
        const u16 luSectionCount = lpPlayerHullRuntime->GetSectionSpanVehicleCount(luSpanIndex);

        f32 lfPercentage;
        if (lpSpan->GetMaxVehicleCount() != 0)
        {
            lfPercentage = static_cast<f32>(luSectionCount / lpSpan->GetMaxVehicleCount()) * 100.0f;
        }
        else
        {
            lfPercentage = 1000.0f;
        }

        char lchBuffer[512];
        CgsCore::SPrintf(lchBuffer, sizeof(lchBuffer), "%3d : %3d / %3d  %6d%%\n", luSpanIndex,
                         luSectionCount, lpSpan->GetMaxVehicleCount(), static_cast<s32>(lfPercentage));
        lStream << lchBuffer;

        ++liItems;
    }

    if (lStream.GetBuffer()[0] != '\0')
    {
        DrawTextWithOffsets(lDebugRender, &lStream, lfXOffset, lfYOffset);
    }
}

// ARTIST 0x8275C938. Even with another local player, this reads car zero and
// emits the original warning. Array::GetItem retains the empty-array assertion.
void DebugComponent::DrawPlayerCarHullId(CgsDev::Debug2DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule != 0, "mpModule != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 3331);
    CGS_ASSERT_AT(lpDisplay != 0, "lpDisplay != NULL", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 3332);
    // The warning is shown in online modes: ARTIST tests mbIsOnlineGameMode (DWARF h:715, lbzx +0x717DC at
    // 0x8275C9B4); DWARF :3329 names the buffer lacBuffer, the hull read goes through Array<u16,9>::operator[].
    if (mpModule->mbIsOnlineGameMode)
        lpDisplay->DrawText("Warning: Hull ID is for car zero, not player",
                      40.0f, 100.0f, 16.0f, rw::RGBA(255, 0, 0, 255));
    char lacBuffer[256];
    CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "Traf Hull: %u",
                    static_cast<u32>(mpModule->maaRaceCarHulls[0][0]));
    lpDisplay->DrawText(lacBuffer, KF_JUNCTION_FUP_MAX_RADIUS, 100.0f, 16.0f, rw::RGBA(255, 255, 255, 255));
}

// ARTIST 0x8275CA58. There is no cull or live vehicle check on the showtime-info list.
void DebugComponent::DrawShowtime(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    lpDisplay->DrawSolidSphere(mpModule->mShowtimePlayerLandingPos2D, 0.2f, rw::RGBA(255, 0, 0, 255));
    lpDisplay->DrawSolidSphere(mpModule->mShowtimePlayerGroundPos, 0.2f, rw::RGBA(255, 255, 0, 255));

    for (u32 luIndex = 0; luIndex < mpModule->muShowtimeVehicleInfoCount; ++luIndex)
    {
        const ShowtimeVehicleInfo* lpShowtimeInfo = &mpModule->maShowtimeVehicleInfoList[luIndex];
        CGS_ASSERT_AT(lpShowtimeInfo, "lpShowtimeInfo", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 3364);

        const Matrix44Affine lVehicleTransform = mpModule->GetVehicleTransform(lpShowtimeInfo->muVehicleIndex);
        const Vector3 lVehiclePos = lVehicleTransform.GetW();

        const Vehicle* lpVehicle = mpModule->GetVehicle(lpShowtimeInfo->muVehicleIndex);
        CGS_ASSERT_AT(lpVehicle, "lpVehicle", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 3370);

        if ((lpShowtimeInfo->muFlags & 2) != 0)
        {
            Vector3 lDebugRenderPos = lVehiclePos;
            lDebugRenderPos.Y() += 3.6f; // 0x820C2520
            lpDisplay->DrawSolidSphere(lDebugRenderPos, 0.2f, rw::RGBA(0, 255, 0, 255));
        }

        if (lpVehicle->IsAlive())
        {
            lpDisplay->DrawSolidSphere(lpVehicle->GetTargetPos(), 0.2f, rw::RGBA(0, 255, 255, 100));
        }
    }

    const VecFloat lfBoxSize = 0.15f;
    const Vector3 lInf(-lfBoxSize, -lfBoxSize, -lfBoxSize);
    const Vector3 lSup(lfBoxSize, lfBoxSize, lfBoxSize);
    Matrix44Affine lMatrix;

    for (u32 luVehicle = 0; luVehicle < KU_MAX_TOTAL_TRAFFIC; ++luVehicle)
    {
        const Vehicle* lpVehicle = &mpModule->maVehicles[luVehicle];
        if (lpVehicle->IsAlive() && lpVehicle->IsPhysical() && lpVehicle->IsSympatheticallyCrashing())
        {
            lMatrix = mpModule->GetVehicleTransform(luVehicle);
            lMatrix.GetW() += Vector3(0.0f, 3.0f, 0.0f);
            lpDisplay->DrawSolidBox(lInf, lSup, lMatrix, rw::RGBA(200, 200, 0, 255));

            const CgsSceneManager::EntityId lTargetEntity = lpVehicle->GetSympatheticCrashTarget();
            if (lTargetEntity.GetOwner() == 2)
            {
                Matrix44Affine lTargetMatrix = mpModule->GetVehicleTransform(lTargetEntity.GetEntityIndex());
                lTargetMatrix.GetW() += Vector3(0.0f, 3.0f, 0.0f);
                lpDisplay->DrawLine(lMatrix.GetW(), lTargetMatrix.GetW(), rw::RGBA(200, 200, 0, 255));
                lpDisplay->DrawSolidBox(lInf, lSup, lTargetMatrix, rw::RGBA(255, 0, 0, 255));
            }
        }
    }
}

// DWARF BrnTrafficDebugComponent.cpp:3442, PS3 0x9895F8. ARTIST expands it in RenderWorld (0x82764214..0x8276425C).
void DebugComponent::DrawJunctionFUPDetection(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    rw::RGBA lColour;
    lColour.m_rgba = (mpModule->mfJunctionFUP < KF_JUNCTION_FUP_SCORE_NEEDS_ACTION)
        ? 0x64640000u : 0x640000FFu;
    lpDisplay->DrawSolidSphere(mpModule->mAveragePhysicalCentre, KF_JUNCTION_FUP_MAX_RADIUS, lColour);
}

// @0x82750748. Only fire the clear when the local-player cache is valid.
void DebugComponent::OnKillNearPlayer(void* lpUserData)
{
    // DWARF cpp:3469 lpThis; TrafficEntityModule::KillAllTrafficNearPlayer inlined (h:2819).
    DebugComponent* lpThis = static_cast<DebugComponent*>(lpUserData);
    lpThis->mpModule->KillAllTrafficNearPlayer();
}

// ARTIST export hole 0x827553A8..82755844. DecFIGS 0x990D24 confirms const;
// muCurrentVehicleToPick must be mutable (same real u32 member, no new storage).
void DebugComponent::DrawPickedVehicle(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    CGS_ASSERT_AT(mpModule, "mpModule", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 3483);

    const Matrix44Affine lCameraTransform = mpModule->mCameraLastFrame.GetTransform();
    rw::RGBA lCamBoxColour(255, 255, 0, 255);

    muCurrentVehicleToPick = 0xFFFFFFFF;
    VecFloat lfClosestDistSq = 9000000.0f; // 0x820C1F1C
    CgsGeometric::Sphere lClosestSphere;

    for (u32 luVehicle = 0; luVehicle < KU_MAX_TOTAL_TRAFFIC; ++luVehicle)
    {
        const Vehicle* lpVehicle = &mpModule->maVehicles[luVehicle];
        const Matrix44Affine lVehicleMatrix = mpModule->GetVehicleTransform(luVehicle);
        if (lpVehicle->IsAlive() && !ShouldObjectBeCulled(lVehicleMatrix.GetW(), lpDisplay))
        {
            const VehicleTypeRuntime* lpVehicleTypeRuntime = &mpModule->maVehicleTypeRuntime[lpVehicle->muVehicleType];
            const Vector3 lVehicleHalfSize = lpVehicleTypeRuntime->GetBBoxHalfSize();

            // The sphere sits on the transform's position, without the bounding box offset (0x82755524..0x82755538).
            CgsGeometric::Sphere lVehicleSphere;
            lVehicleSphere.Set(lVehicleMatrix.GetW(), lVehicleHalfSize.GetZ());

            // DWARF names a bool; ARTIST tests the mask TestLineSphere returns, with no 0/1 value in between (0x82755588).
            const rw::math::vpu::MaskScalar lbIntersect = CgsGeometric::TestLineSphere(lVehicleSphere, lCameraTransform.GetW(), lCameraTransform.GetZ(), 500.0f);
            if (lbIntersect.GetBool())
            {
                const Vector3 lDiff = lVehicleSphere.GetPosition() - lCameraTransform.GetW();
                const VecFloat lfDiffSq = rw::math::vpu::MagnitudeSquared(lDiff);
                if (lfDiffSq < lfClosestDistSq)
                {
                    lfClosestDistSq = lfDiffSq;
                    lClosestSphere = lVehicleSphere;
                    muCurrentVehicleToPick = luVehicle;
                }
            }
            else
            {
                lpDisplay->DrawSphere(lVehicleSphere.GetPosition(), lVehicleSphere.GetRadius(), rw::RGBA(0, 100, 0, 255));
            }
        }
    }

    if (muCurrentVehicleToPick != 0xFFFFFFFF)
    {
        lpDisplay->DrawSphere(lClosestSphere.GetPosition(), lClosestSphere.GetRadius(), rw::RGBA(255, 0, 0, 255));
        lCamBoxColour = rw::RGBA(255, 0, 0, 255);
    }

    if (mpModule->muDEBUGPickedVehicle != 0xFFFFFFFF)
    {
        const Vehicle* lpVehicle = mpModule->GetVehicle(mpModule->muDEBUGPickedVehicle);
        const Matrix44Affine lVehicleMatrix = mpModule->GetVehicleTransform(mpModule->muDEBUGPickedVehicle);
        const VehicleTypeRuntime* lpVehicleTypeRuntime = &mpModule->maVehicleTypeRuntime[lpVehicle->muVehicleType];
        const Vector3 lVehicleHalfSize = lpVehicleTypeRuntime->GetBBoxHalfSize();
        const Vector3 lInf = lpVehicleTypeRuntime->GetBBoxOffset() - lVehicleHalfSize;
        const Vector3 lSup = lpVehicleTypeRuntime->GetBBoxOffset() + lVehicleHalfSize;
        lpDisplay->DrawBox(lInf, lSup, lVehicleMatrix, rw::RGBA(255, 255, 255, 255));
    }

    const f32 KF_CAM_BOX_SIZE = 0.08f; // 0x820C1F18
    const Vector3 lCamInf(-KF_CAM_BOX_SIZE, -KF_CAM_BOX_SIZE, -KF_CAM_BOX_SIZE);
    const Vector3 lCamSup(KF_CAM_BOX_SIZE, KF_CAM_BOX_SIZE, KF_CAM_BOX_SIZE);
    Matrix44Affine lCamBoxMatrix;
    lCamBoxMatrix.SetIdentity();
    lCamBoxMatrix.SetW(lCameraTransform.GetW() + lCameraTransform.GetZ() * 10.0f);
    lpDisplay->DrawBox(lCamInf, lCamSup, lCamBoxMatrix, lCamBoxColour);
}

// @0x82750788. Copy the component's selected vehicle id to the module's pick latch.
void DebugComponent::OnPickVehicle(void* lpUserData)
{
    DebugComponent* const lpComponent = static_cast<DebugComponent*>(lpUserData);
    lpComponent->mpModule->muDEBUGPickedVehicle = lpComponent->muCurrentVehicleToPick;
}

// @0x827614D8. Reload the module's current fuzzy behavior resource.
void DebugComponent::ReloadBehaviourData(void* lpUserData)
{
    DebugComponent* const lpComponent = static_cast<DebugComponent*>(lpUserData);
    CGS_ASSERT_AT(lpComponent,
        "lpComponent", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 3593 /* ARTIST 0x827614FC */);
    lpComponent->mpModule->mFuzzyBehaviours.ReloadBehaviours();
}

// ARTIST 0x827507A0. ABI: v1=from, v2=to, r4=packed rw::RGBA, r5=renderer.
// ARTIST 0x827507A0. DWARF BrnTrafficDebugComponent.cpp:3613-3627 (locals); PS3 lines :3629-:3631 are the three lines.
void DebugComponent::DrawArrow(const Vector3 lStart, const Vector3 lEnd, rw::RGBA luColour,
                               CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    const Vector3 lLine = lEnd - lStart;

    Vector3 lAt;
    f32 lfLength = rw::math::vpu::NormalizeReturnMagnitude(lLine, lAt);

    const Vector3 lUp(0.0f, 1.0f, 0.0f);
    const Vector3 lRight = rw::math::vpu::Normalize(rw::math::vpu::Cross(lUp, lAt));

    const f32 lfArrowSize = rw::math::vpu::Min(lfLength * KF_ARROWHEAD_PROPORTION, KF_MAX_ARROWHEAD_SIZE);

    const Vector3 lLeftArrowPt = lEnd - lAt * lfArrowSize - lRight * lfArrowSize;
    const Vector3 lRightArrowPt = lEnd - lAt * lfArrowSize + lRight * lfArrowSize;

    lpDisplay->DrawLine(lStart, lEnd, luColour);
    lpDisplay->DrawLine(lEnd, lLeftArrowPt, luColour);
    lpDisplay->DrawLine(lEnd, lRightArrowPt, luColour);
}

// DrawArrow shifted sideways by lfOffset along the horizontal perpendicular of the arrow
// (world up crossed with its direction), so two opposing links draw side by side.
void DebugComponent::DrawOffsetArrow(const Vector3 lStart, const Vector3 lEnd, f32 lfOffset, rw::RGBA luColour,
                                     CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    const Vector3 lAt = rw::math::vpu::Normalize(lEnd - lStart);
    const Vector3 lUp(0.0f, 1.0f, 0.0f);
    const Vector3 lRight = rw::math::vpu::Normalize(rw::math::vpu::Cross(lUp, lAt));

    DrawArrow(lStart + lRight * lfOffset, lEnd + lRight * lfOffset, luColour, lpDisplay);
}

// ARTIST 0x82750AE8. stwu allocates 0x10C0 and the stream's capacity is 0x1000:
// the local buffer is 4096 bytes despite Hex-Rays' 96-byte array declaration.
void DebugComponent::DrawTextWithOffsets(CgsDev::DebugRender& lrDisplay,
                                          CgsDev::StrStream* lpStream,
                                          f32 lfX, f32 lfY) const
{
    // DWARF BrnTrafficDebugComponent.cpp:3774..:3782.
    char lacBuffer[4096];
    CgsDev::StrStream lStream(lacBuffer, sizeof(lacBuffer));
    s32 liCharIndex = 0;
    f32 lfYOffset = lfY;
    s32 liCharCount = 0;
    for (;;)
    {
        char lcChar = lpStream->GetBuffer()[liCharIndex];
        lStream << lcChar;
        if (lcChar == '\0')
            break;
        if (lcChar == '\n' || (liCharCount > 128 && lcChar == ' '))
        {
            lrDisplay.Draw2DText(lStream.GetBuffer(), lfX, lfYOffset, KF_DEBUG_TEXT_SIZE, rw::RGBA(255, 255, 255, 255));
            lStream.Reset();
            lfYOffset += KF_DEBUG_TEXT_SIZE;
            liCharCount = 0;
        }
        ++liCharIndex;
        ++liCharCount;
    }
    lrDisplay.Draw2DText(lStream.GetBuffer(), lfX, lfYOffset, KF_DEBUG_TEXT_SIZE, rw::RGBA(255, 255, 255, 255));
    lStream.Reset();
}

// ARTIST 0x82755848. DecFIGS .h:3924 confirms types/order; f1/f2 are half-width/height,
// f3/f4 are full-scale/value, and r7/r8 are outline/fill colors. v1=position, v2=offset.
void DebugComponent::RenderVerticalMeter(CgsDev::Debug3DImmediateRender* lpDisplay,
                                         const Vector3 lBasePosition, const Vector2 lBaseOffset,
                                         f32 lfBarWidth, f32 lfBarHeight,
                                         rw::RGBA lBarScaleColour, rw::RGBA lBarMarkerColour,
                                         f32 lfReadingMax, f32 lfReading) const
{
    CGS_ASSERT_AT(lpDisplay, "lpDisplay", CGS_ARTIST_UNITY_BRNTRAFFICDEBUGCOMPONENT_CPP_FILE, 3926);

    Vector3 lScreenBase = rw::math::vpu::TransformPoint(lBasePosition, lpDisplay->GetViewProjectionMatrix());
    if (lScreenBase.GetZ() < rw::math::fpu::TOLERANCE)   // 0x820C0BC4, behind EPSILON
    {
        return;
    }

    Matrix44 lInvVP = rw::math::vpu::Inverse(lpDisplay->GetViewProjectionMatrix());
    Vector3 lScreenUp = lInvVP.yAxis;
    Vector3 lScreenRight = lInvVP.xAxis;
    lScreenRight *= lpDisplay->GetVirtualScreenSize().Y() / lpDisplay->GetVirtualScreenSize().X();

    Vector3 lRenderBase = lBasePosition + lScreenRight * lBaseOffset.GetX() + lScreenUp * lBaseOffset.GetY();

    Vector3 lHDelta = lScreenRight * lfBarWidth;
    Vector3 lTopOfBar = lRenderBase + lScreenUp * lfBarHeight;
    Vector3 lMiddleOfBar = lRenderBase + lScreenUp * (lfBarHeight * 0.5f);

    lpDisplay->DrawLine(lRenderBase, lRenderBase + lScreenUp * lfBarHeight, lBarScaleColour);

    lpDisplay->DrawLine(lRenderBase - lHDelta, lRenderBase + lHDelta, lBarScaleColour);
    lpDisplay->DrawLine(lTopOfBar - lHDelta, lTopOfBar + lHDelta, lBarScaleColour);
    lpDisplay->DrawLine(lMiddleOfBar - lHDelta, lMiddleOfBar + lHDelta, lBarScaleColour);

    f32 lfScaledReading = rw::math::fpu::Clamp(lfReading / lfReadingMax, 0.0f, 1.0f) * lfBarHeight;

    Vector3 lVDelta = lScreenUp * lfScaledReading;
    Vector3 lBarBL = lRenderBase - lHDelta;
    Vector3 lBarBR = lRenderBase + lHDelta;
    Vector3 lBarTR = lBarBR + lVDelta;
    Vector3 lBarTL = lBarBL + lVDelta;
    lpDisplay->DrawSolidQuad(lBarBL, lBarBR, lBarTR, lBarTL, lBarMarkerColour);
}

} // namespace BrnTraffic
