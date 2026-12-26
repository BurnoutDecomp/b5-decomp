
#define CGS_ARTIST_UNITY_BRNAIDEBUGCOMPONENT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/BrnAIDebugComponent.cpp"
#include "GameSource/World/AI/BrnAIDebugComponent.h"

#include "GameSource/World/AI/BrnAIModule.h"                                      // BrnAI::AIModule (member-pointer completeness)
#include "GameSource/World/AI/BrnAICar.h"
#include "GameSource/World/AI/BrnAIDriver.h"
#include "GameSource/World/AI/BrnAIAggression.h"
#include "GameSource/World/AI/BrnAIPortal.h"
#include "GameSource/World/AI/BrnAIDebugUtils.h"
#include "GameSource/World/AI/BrnAIUtils.h"                                       // Convert2DVectorTo3D
#include "SDKs/XboxMath/XMVectorACos.h"
#include <cmath>
#include "GameSource/World/AI/BrnAIBuzzBy.h"
#include "GameSource/BurnoutConstants.h"                                           // EActiveRaceCarIndex operator++
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"                      // CgsCore::KF_MPS_TO_MPH (.bss 0x830180B0)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"                       // CgsDev::SimpleStrStream
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameSource/World/AI/Route/BrnRoute.h"                                    // Route / RouteNode (state table)
#include "SharedClasses/AI/AISectionsResourceType.h"
#include "rw/math/vpu/vector3_operation.h"                                         // Magnitude / operator-
#include "rw/math/vpu/vector2_operation.h"                                         // DrawAISectionEdge: Vector2 operator- / Normalize / Magnitude
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/BrnAIDebugComponent.cpp"

// BrnAI::AIDebugComponent -- the in-game "Main AI" debug overlay. Reconstructed from the X360
// ARTIST build (function addresses cited per method) cross-checked against the DecFIGS DWARF
// (member names / virtual shape) and the recovered base CgsDev::DebugComponent.
//
// Bodied in this TU: GetName / GetPath, the HUD path (RenderHUD with the inlined
// DrawDriftingDebug, DrawAIStatesTable and its StateTable* cursor helpers) and DrawAIStatesOnCar.
// Their member reads are on the homed AICar / AIDriver / AIAggression records, and the toggle each
// one reads is pinned by its byte offset in this object (+0x18 mbDrawCarUnderSection .. +0x39
// mbDrawDriftingDebug, +0x40/+0x44 the state-table cursor). RenderWorld and the 3D
// per-car draw helpers (DrawAICarRoute / DrawAICarSection / DrawCarControlData /
// DrawAggressiveTargetPoints / DrawAggressiveWarning / DrawCarIndices / DrawChevrons /
// DrawPortalTargets / DrawDirectDestinationVector / DrawResetOnTrackAISection / DrawAISectionEdge)
// are not bodied here.


namespace BrnAI
{
    // DWARF BrnAIDebugComponent.cpp:34..:183, in declaration order, with the image's values.
    // The class constants (declared h:200..:231): the two sizes are dynamically initialised
    // (K_CURRENT_CAR_SIZE .bss 0x8300D730, read by DrawAICarRoute 0x82773674), the colours are .data
    // 0x82F3039C..0x82F303DC, read from storage (r, g, b, a from the PS3 initialiser 0x9BC1B4), and the
    // scalars are ARTIST's AI unity .rdata 0x820C4350..0x820C4378 word for word.
    const Vector3  AIDebugComponent::K_CAR_SIZE(2.0f, 200.0f, 2.0f);                          // :34
    const Vector3  AIDebugComponent::K_CURRENT_CAR_SIZE(3.0f, 200.0f, 3.0f);                  // :35
    const rw::RGBA AIDebugComponent::KU_CAR_COLOUR(255, 68, 34, 255);                         // :36
    const rw::RGBA AIDebugComponent::KU_STATE_TEXT_COLOUR(255, 98, 64, 255);                  // :37
    const rw::RGBA AIDebugComponent::KU_HIGHLIGHT_TEXT_COLOUR(255, 255, 64, 255);             // :38
    const rw::RGBA AIDebugComponent::KU_UBER_HIGHLIGHT_TEXT_COLOUR(255, 255, 184, 255);       // :39
    const rw::RGBA AIDebugComponent::KU_CURRENT_CAR_COLOUR(170, 170, 170, 255);               // :40
    const rw::RGBA AIDebugComponent::KU_ROUTE_LINE_COLOUR(240, 0, 0, 255);                    // :41
    const rw::RGBA AIDebugComponent::KU_ROUTE_NODE_COLOUR(170, 0, 0, 255);                    // :42
    const rw::RGBA AIDebugComponent::KU_RACING_LINE_COLOUR1(0, 0, 255, 255);                  // :43
    const rw::RGBA AIDebugComponent::KU_RACING_LINE_COLOUR2(128, 128, 255, 255);              // :44
    const rw::RGBA AIDebugComponent::KU_TARGET_LINE_COLOUR(136, 136, 255, 255);               // :45
    const rw::RGBA AIDebugComponent::KU_CURRENT_NODE_COLOUR(0, 0, 0, 255);                    // :46
    const rw::RGBA AIDebugComponent::KU_VELOCITY_LINE_COLOUR(255, 0, 255, 255);               // :47
    const rw::RGBA AIDebugComponent::KU_LOOKAHEAD_LINE_COLOUR(255, 255, 0, 255);              // :48
    const rw::RGBA AIDebugComponent::KU_DRIVER_TARGET_LINE_COLOUR(0, 255, 255, 255);          // :49
    const rw::RGBA AIDebugComponent::KU_AGGRESSIVE_COLOUR(255, 0, 0, 255);                    // :50
    const rw::RGBA AIDebugComponent::KU_TRAFFIC_LINE_COLOUR(0, 255, 255, 255);                // :51
    const rw::RGBA AIDebugComponent::KU_BRAKING_COLOUR(0, 0, 0, 255);                         // :52
    const s32      AIDebugComponent::KI_NUM_SECTIONS_DISPLAYED = 2;                           // :53  0x820C4350
    const f32      AIDebugComponent::KF_ROUTE_NODE_SIZE = 2.0f;                               // :54  0x820C4354
    const f32      AIDebugComponent::KF_CAR_YOFFSET = -2.0f;                                  // :55  0x820C4358
    const f32      AIDebugComponent::KF_ROUTE_YOFFSET = 2.0f;                                 // :56  0x820C435C
    const f32      AIDebugComponent::KF_AT_DISPLAY_VECTOR_LENGTH = 15.0f;                     // :57  0x820C4360
    bool           AIDebugComponent::msbDriversStayStill = false;                             // :59  .bss 0x8300D604
    bool           AIDebugComponent::msbDriversMaxAggression = false;                         // :60  .bss 0x8300D605
    const f32      AIDebugComponent::KF_STATE_TABLE_X = 50.0f;                                // :63  0x820C4364
    const f32      AIDebugComponent::KF_STATE_TABLE_Y = 50.0f;                                // :64  0x820C4368
    const f32      AIDebugComponent::KF_STATE_TABLE_SPACING_X = 130.0f;                       // :65  0x820C436C
    const f32      AIDebugComponent::KF_STATE_TABLE_HEADER_SPACING_X = 180.0f;                // :66  0x820C4370
    const f32      AIDebugComponent::KF_STATE_TABLE_SPACING_Y = 20.0f;                        // :67  0x820C4374
    const f32      AIDebugComponent::KF_STATE_TABLE_FONT_SIZE = 16.0f;                        // :68  0x820C4378

    // The PID graph's reference lines (OnActivate's AddFloat): :70 .bss 0x8300D608, :71/:72 .data
    // 0x82F30180/0x82F30184 (PS3 OnActivate 0x9BF268 names all three). The dump marks only :182/:183
    // `extern`: these file-scope variables and the pointer tables below are internal (static), which is
    // why ARTIST addresses the tables off one anchor (DrawAIStatesOnCar 0x8277ECA8: r25 = 0x82F30218,
    // KAPC_BEHAVIOUR at r25 - 0x90).
    static f32 KF_ZERO_FLOAT = 0.0f;                                                                  // :70
    static f32 KF_MINUS_ONE_FLOAT = -1.0f;                                                            // :71
    static f32 KF_ONE_FLOAT = 1.0f;                                                                   // :72

    const f32 KF_STRAIGHT_ANGLE = 180.0f;                                                      // :74  0x820C437C
    const f32 KF_RIGHT_ANGLE = 90.0f;                                                          // :75  0x820C4380
    const f32 KF_DEFAULT_CRUISE_SPEED = 80.0f;                                                 // :76  0x820C4384

    // The state table's name tables (DWARF types): the char[N][64] ones are .rdata (0x820C4388 /
    // 0x820C4548 / 0x820C4688), the `const char *[N]` ones arrays of non-const pointers in .data
    // (0x82F30188 / 0x82F301B4 / 0x82F301DC / 0x82F30218 / 0x82F30230), reloaded on each use.
    const s32 KI_MAX_ROUTE_FIND_STRING_LENGTH = 64;                                            // :78
    const char KAAC_ROUTE_FINDING_STYLE[7][KI_MAX_ROUTE_FIND_STRING_LENGTH] =                  // :79
    {
        "FreeRoam", "Race", "RoadRage", "Pursuit", "AvoidPlayer", "AlwaysStraight", "MarkedMan",
    };
    const char KAAC_SPEED_SELECTION_METHOD[5][KI_MAX_ROUTE_FIND_STRING_LENGTH] =               // :92
    {
        "FreeRoam", "Race", "MatchPlayer", "Personality", "Top",
    };
    static const char* KAPC_BEHAVIOUR[11] =                                                           // :102
    {
        "Stop", "RollingStart", "DriveThru", "Cruising", "Fighting", "QuickTurn", "SlowTurn",
        "Crashing", "Donut", "PostRaceWin", "PostRaceLose",
    };
    const char KAAC_DRIFT_BEHAVIOUR[4][KI_MAX_ROUTE_FIND_STRING_LENGTH] =                      // :118
    {
        "Normal", "Start", "Drift", "Exit",
    };
    static const char* KAPC_BIAS_NAMES[10] =                                                          // :127
    {
        "Race", "RaceDangerous", "Slam", "RoadRage", "CloseToPlayer", "SlamRivals", "HitOncoming",
        "SlamDangerous", "NoHNGCentering", "VeerAwayFromPlayer",
    };
    static const char* KAPC_AGGRESSION_STATE_NAMES[15] =                                              // :144
    {
        "OutOfRange", "OvertakeToSlam", "DropBackToSlam", "AttackSlam", "Wait", "Veer", "Passive",
        "FallPast", "BeFodder", "ClipOffBehind", "OvertakeFast", "OvertakeSlowly", "SpurtForward",
        "VeerExtreme", "HangAroundAhead",
    };
    static const char* KAPC_SPEED_MATCHING_NAMES[6] =                                                 // :164
    {
        "Disabled", "Enabled", "Slower", "SlowToClip", "OvertakeFast", "OvertakeSlowly",
    };
    static const char* KAPC_PERSONALITY_TYPE_NAMES[2] =                                               // :175
    {
        "Racing", "Aggression",
    };

    // DWARF :182/:183: non-const namespace globals. K_DRIFT_TEXT_POSITION is dynamically initialised
    // into .bss 0x8300D760 (CRT 0x82C69148: 400 from 0x8200889C, 500 from 0x820C478C); KF_DRIFT_TEXT_SIZE
    // is .data 0x82F30238 (20.0), read from storage by RenderHUD's inlined DrawDriftingDebug (0x8277E52C).
    Vector2 K_DRIFT_TEXT_POSITION(400.0f, 500.0f);                                             // :182
    f32 KF_DRIFT_TEXT_SIZE = 20.0f;                                                            // :183

    // The marked-man tunables OnActivate registers (PS3 0x9BF268 names all four): DWARF
    // BrnAICar.cpp:111/:112 and BrnAIAggression.cpp:74/:75, the non-const file-scope globals of
    // those unity members (.data 0x82F30170/0x82F30174, .bss 0x8300D6F0/0x8300D714). The unity TU
    // sees their definitions; these declarations let this member also compile on its own. DWARF does not mark the first
    // two `extern`: they are internal, and OnActivate addresses them off KF_ONE_FLOAT's anchor (0x8277E7B0..0x8277E820).
    extern f32 KF_MARKED_MAN_MIN_AGGRESSION;
    extern f32 KF_MARKED_MAN_MAX_AGGRESSION;
    extern f32 KF_MAX_MAX_MARKED_MAN_OVERTAKE_SPEED;
    extern f32 KF_MAX_MIN_MARKED_MAN_OVERTAKE_SPEED;

namespace
{
    __vector4 DebugRcpSqrt2(__vector4 lSquared)
    {
        const __vector4 lOne = __vcfsx(__vspltisw(1), 0);
        const __vector4 lHalf = __vcfsx(__vspltisw(1), 1);
        __vector4 lEstimate = __vrsqrtefp(lSquared);
        __vector4 lCorrection = __vnmsubfp(lSquared, __vmulfp(lEstimate, lEstimate), lOne);
        lEstimate = __vmaddfp(__vmulfp(lEstimate, lHalf), lCorrection, lEstimate);
        lCorrection = __vnmsubfp(lSquared, __vmulfp(lEstimate, lEstimate), lOne);
        return __vmaddfp(__vmulfp(lEstimate, lHalf), lCorrection, lEstimate);
    }

    __vector4 DebugDot2(__vector4 lLeft, __vector4 lRight)
    {
        const __vector4 lProduct = __vmulfp(lLeft, lRight);
        return __vaddfp(__vspltw(lProduct, 0), __vspltw(lProduct, 1));
    }
    Vector3 NormalizeDebugVector(Vector3 lVector);

    // ARTIST8278BE6C..AC and 8278C020..3C use one rsqrt refinement.
    Vector3 NormalizeDebugVectorOne(Vector3 lVector)
    {
        const __vector4 lDot = __vmsum3fp(lVector.mV, lVector.mV);
        const __vector4 lOne = __vcfsx(__vspltisw(1), 0);
        const __vector4 lHalf = __vcfsx(__vspltisw(1), 1);
        __vector4 lEstimate = __vrsqrtefp(lDot);
        const __vector4 lCorrection = __vnmsubfp(lDot, __vmulfp(lEstimate, lEstimate), lOne);
        lEstimate = __vmaddfp(__vmulfp(lEstimate, lHalf), lCorrection, lEstimate);
        Vector3 lResult; lResult.mV = __vmulfp(lVector.mV, lEstimate);
        return lResult;
    }

    f32 DebugLength3(Vector3 lVector)
    {
        const __vector4 lSquared = __vmsum3fp(lVector.mV, lVector.mV);
        const __vector4 lZero = __vspltisw(0);
        return __vsel(__vmulfp(lSquared, DebugRcpSqrt2(lSquared)), lZero,
                      __vcmpeqfp(lZero, lSquared)).x;
    }

    f32 DebugClampedDot3(Vector3 lLeft, Vector3 lRight)
    {
        const __vector4 lOne = __vcfsx(__vspltisw(1), 0);
        const __vector4 lMinusOne = __vcfsx(__vspltisw(-1), 0);
        return __vminfp(__vmaxfp(__vmsum3fp(lLeft.mV, lRight.mV), lMinusOne), lOne).x;
    }

    // ARTIST827738F8 uses an unguarded rsqrt estimate and two refinements.
    Vector3 NormalizeDebugVector(Vector3 lVector)
    {
        const __vector4 lDot = __vmsum3fp(lVector.mV, lVector.mV);
        const __vector4 lOne = __vcfsx(__vspltisw(1), 0);
        const __vector4 lHalf = __vcfsx(__vspltisw(1), 1);
        __vector4 lEstimate = __vrsqrtefp(lDot);
        __vector4 lCorrection = __vnmsubfp(lDot, __vmulfp(lEstimate, lEstimate), lOne);
        lEstimate = __vmaddfp(__vmulfp(lEstimate, lHalf), lCorrection, lEstimate);
        lCorrection = __vnmsubfp(lDot, __vmulfp(lEstimate, lEstimate), lOne);
        lEstimate = __vmaddfp(__vmulfp(lEstimate, lHalf), lCorrection, lEstimate);
        Vector3 lResult; lResult.mV = __vmulfp(lVector.mV, lEstimate);
        return lResult;
    }

    // The route section after the car's next route node, 0x7FFF when there is none.
    u16 GetNextNextRouteSectionIndex(const AICar* lpCar)
    {
        if (lpCar->HasValidRoute())
        {
            const s32 liNode = lpCar->GetNextRouteNodeIndex() + 1;
            if (liNode >= 0 && liNode < lpCar->GetRoute()->GetNodeCount())
            {
                return lpCar->GetRoute()->GetNode(liNode)->GetSectionIndex();
            }
        }
        return 0x7FFF;
    }

}

void AIDebugComponent::AssertNativeLayout()
{
    CGS_STATIC_ASSERT((offsetof(AIDebugComponent, mbDrawAICarStatesTable) == 0x19), "ARTIST states table flag");
    CGS_STATIC_ASSERT((offsetof(AIDebugComponent, mbDrawAICarStatesOnCar) == 0x1D), "ARTIST states on car flag");
    CGS_STATIC_ASSERT((offsetof(AIDebugComponent, mbDrawAICarRoute) == 0x29), "ARTIST route flag");
    CGS_STATIC_ASSERT((offsetof(AIDebugComponent, mbDrawAllDriverData) == 0x2C), "ARTIST all driver flag");
    CGS_STATIC_ASSERT((offsetof(AIDebugComponent, mbDrawPortalTargets) == 0x2E), "ARTIST portal flag");
    CGS_STATIC_ASSERT((offsetof(AIDebugComponent, mbDrawControlData) == 0x31), "ARTIST controls flag");
    CGS_STATIC_ASSERT((offsetof(AIDebugComponent, mbDrawHNGMap) == 0x37), "ARTIST HNG flag");
    CGS_STATIC_ASSERT((offsetof(AIDebugComponent, mPIDCoefficientsGraph) == 0x48), "PID graph offset");
    CGS_STATIC_ASSERT((offsetof(AIDebugComponent, mSteerAngleVsPIDOutputGraph) == 0x1C98), "steering graph offset");
    CGS_STATIC_ASSERT((offsetof(AIDebugComponent, mPIDDebugData) == 0x38E8), "PID debug data offset");
    CGS_STATIC_ASSERT((sizeof(AIDebugComponent) == 0x38F8), "AI debug size");
}

// ARTIST 0x82767090: the portal-target flag at +0x2e is deliberately untouched.
void AIDebugComponent::Construct(AIModule* lpAIModule)
{
    // The PS3 0x9B5668 member order (ControlData / AggressiveTargetPoints / AggressiveWarning
    // before DirectVector / DestinationVector), with miCurrentAICar stored after the drift flags
    // as ARTIST does (0x82767180): the base DebugComponent::Construct (ARTIST bl 0x8284CB38, the
    // folded empty body), the :204 assert, then the members; mbDrawPortalTargets (+0x2E) is not
    // initialised (no store in either build).
    CgsDev::DebugComponent::Construct();
    CGS_ASSERT_AT(lpAIModule != 0, "lpAIModule != NULL", CGS_ARTIST_UNITY_BRNAIDEBUGCOMPONENT_CPP_FILE, 204);
    mpAIModule = lpAIModule;
    mpAISectionsData = 0;
    mbDrawCarUnderSection = false;
    mbDrawAICarStatesTable = false;
    mbDrawSpeedCalculationStateOnTable = false;
    mbDrawrPersonalityOnTable = false;
    mbDrawBuzzTime = false;
    mbDrawAICarStatesOnCar = false;
    mbDrawBehaviourOnCar = false;
    mbDrawProximityOnCar = false;
    mbDrawSpeedOnCar = false;
    mbDrawFanModeOnCar = false;
    mbDrawSpeedMatchingOnCar = false;
    mbDrawAggressionStateOnCar = false;
    mbDrawAggressionLevelOnCar = false;
    mbDrawPersonalityTypeOnCar = false;
    mbDrawScheduleOffsetOnCar = false;
    mbDrawInvulnerabilityOnCar = false;
    mbDrawPlayerSlowSpeedTimeOnCar = false;
    mbDrawAICarRoute = false;
    mbDrawCurrentSection = false;
    mbDrawResetOnTrackSection = false;
    mbDrawAllDriverData = false;
    mbDrawRacingLines = false;
    mbDrawControlData = false;
    mbDrawAggressiveTargetPoints = false;
    mbDrawAggressiveWarning = false;
    mbDrawDirectVector = false;
    mbDrawDestinationVector = false;
    mbDrawNearbyVehicles = false;
    mbDrawCarIndices = false;
    mbDrawChevrons = false;
    mbDrawHNGMap = false;
    mbDrawFinishDebugData = false;
    mbDrawDriftingDebug = false;
    mbAlwaysWantToDrift = false;
    mbShowDriftTarget = false;
    miCurrentAICar = 0;
    mfCruisingSpeed = KF_DEFAULT_CRUISE_SPEED;
    mPIDDebugData.Clear();
}

// Inlined by AIModule::Destruct at 0x8276E3C0..0x8276E400.
void AIDebugComponent::Destruct()
{
    // ARTIST (inlined into AIModule::Destruct, unity TU): li r5,0x109 at 0x8276E3DC, then the base
    // DebugComponent::Destruct (bl 0x8284CB38, the folded empty body) at 0x8276E400.
    CGS_ASSERT_AT(mpAIModule != 0, "mpAIModule != NULL", CGS_ARTIST_UNITY_BRNAIDEBUGCOMPONENT_CPP_FILE, 265);
    mpAIModule = 0;
    CgsDev::DebugComponent::Destruct();
}

// ARTIST82796A08: preserve each original flag and per-draw call in console order.
void AIDebugComponent::RenderWorld(CgsDev::Debug3DImmediateRender* lpDisplay)
{
    // ARTIST's baked __FILE__ is a string literal; the `static const char[]` array form changes the order in which
// the XDK hoists the assert literals.
    CGS_ASSERT_AT(mpAIModule != 0, "mpAIModule != NULL", CGS_ARTIST_FILE, 283);
    if (mbDrawAllDriverData)
    {
        mbDrawRacingLines = true;
        mbDrawPortalTargets = true;
        mbDrawDirectVector = true;
        mbDrawControlData = true;
    }
    if (mbDrawAICarStatesOnCar) DrawAIStatesOnCar(lpDisplay);
    if (mbDrawHNGMap)
    {
        AIDriver& lrDriver = mpAIModule->maAIDrivers[0];
        if (lrDriver.mbIsActive && lrDriver.mbIsRacingLineInitialised)
            lrDriver.mRacingLineGenerator.RenderHardNoGoMap(&lrDriver.mRacingLine);
    }
    if (mbDrawAICarRoute) DrawAICarRoute(lpDisplay);
    if (mbDrawCurrentSection) DrawAICarSection(lpDisplay);
    if (mbDrawResetOnTrackSection) DrawResetOnTrackAISection(lpDisplay);
    if (mbDrawPortalTargets) DrawPortalTargets(lpDisplay);
    if (mbDrawDestinationVector) DrawDirectDestinationVector(lpDisplay);
    if (mbDrawControlData) DrawCarControlData(lpDisplay);
    if (mbDrawAggressiveTargetPoints) DrawAggressiveTargetPoints(lpDisplay);
    if (mbDrawAggressiveWarning) DrawAggressiveWarning(lpDisplay);
    if (mbDrawAICarStatesTable) DrawCarIndices(lpDisplay);
    if (mbDrawNearbyVehicles) DrawNearbyVehicles(lpDisplay);
    if (mbDrawCarIndices && !mbDrawAICarStatesTable) DrawCarIndices(lpDisplay);
    if (mbDrawChevrons) DrawChevrons(lpDisplay);
}

// The index of the AI section under the player car (or "Invalid"), the drift state of the current
// AI car, the AI state table and the buzz-by timer.
void AIDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay)
{
    if (mbDrawCarUnderSection)
    {
        AICar* lpAICar = mpAIModule->GetPlayerCar();   // DWARF :389
        if (lpAICar->muBestSectionIndex == 0x7FFF)
        {
            lpDisplay->DrawText("Invalid", K_DRIFT_TEXT_POSITION, 40.0f, rw::RGBA(255, 255, 255, 255), false);
        }
        else
        {
            CgsDev::SimpleStrStream lStream;
            lStream.Reset();
            lStream << static_cast<s32>(lpAICar->muBestSectionIndex);
            lpDisplay->DrawText(lStream.GetBuffer(), K_DRIFT_TEXT_POSITION, 40.0f, rw::RGBA(255, 255, 255, 255), false);
        }
    }

    if (mbDrawDriftingDebug)
    {
        DrawDriftingDebug(lpDisplay);
    }

    if (mbDrawAICarStatesTable)
    {
        DrawAIStatesTable(lpDisplay);
    }

    if (mbDrawBuzzTime)
    {
        mpAIModule->mBuzzBy.DrawBuzzTimer();
    }
}

// @0x827671B8  The component's display name in the debug menu.
const char* AIDebugComponent::GetName() const
{
    return "Main AI";
}

// @0x82767678  The component's debug-menu group path.
const char* AIDebugComponent::GetPath() const
{
    return "AI";
}

// ARTIST 0x8277E578.
void AIDebugComponent::OnActivate()
{
    CgsResource::ResourcePtr<AISectionsData> lAISectionsDataPtr;   // DWARF :464
    lAISectionsDataPtr = mpAIModule->mMapDataHandle;
    mpAISectionsData = lAISectionsDataPtr.GetMemoryResource();

    RegisterVariable(&mbDrawAICarStatesTable, "AI Car States Table", "Draw AI car states table");
    RegisterVariable(&mbDrawSpeedCalculationStateOnTable, "AI Car States Table", "Draw speed calculation state");
    RegisterVariable(&mbDrawrPersonalityOnTable, "AI Car States Table", "Draw personality");
    RegisterVariable(&mbDrawBuzzTime, "AI Car States Table", "Show Buzz Timer");

    RegisterVariable(&mbDrawAICarStatesOnCar, "AI Car States On Car", "Draw AI car states on car");
    RegisterVariable(&mbDrawFanModeOnCar, "AI Car States On Car", "Draw fan mode");
    RegisterVariable(&mbDrawBehaviourOnCar, "AI Car States On Car", "Draw behaviour");
    RegisterVariable(&mbDrawProximityOnCar, "AI Car States On Car", "Draw proximity");
    RegisterVariable(&mbDrawSpeedOnCar, "AI Car States On Car", "Draw speed");
    RegisterVariable(&mbDrawAggressionStateOnCar, "AI Car States On Car", "Draw aggression state");
    RegisterVariable(&mbDrawAggressionLevelOnCar, "AI Car States On Car", "Draw aggression level on car");
    RegisterVariable(&mbDrawPersonalityTypeOnCar, "AI Car States On Car", "Draw personality type on car");
    RegisterVariable(&mbDrawScheduleOffsetOnCar, "AI Car States On Car", "Draw schedule offset on car");
    RegisterVariable(&mbDrawInvulnerabilityOnCar, "AI Car States On Car", "Draw invulnerability on car");
    RegisterVariable(&mbDrawPlayerSlowSpeedTimeOnCar, "AI Car States On Car", "Draw player slow speed time on car");

    RegisterVariable(&KF_MAX_MIN_MARKED_MAN_OVERTAKE_SPEED, "Marked man tweaks", "Min overtake speed");
    RegisterVariable(&KF_MAX_MAX_MARKED_MAN_OVERTAKE_SPEED, "Marked man tweaks", "Max overtake speed");
    RegisterVariable(&KF_MARKED_MAN_MIN_AGGRESSION, "Marked man tweaks", "Min aggression");
    RegisterVariable(&KF_MARKED_MAN_MAX_AGGRESSION, "Marked man tweaks", "Max aggression");
    SetStep(&KF_MARKED_MAN_MIN_AGGRESSION, 0.05f);
    SetStep(&KF_MARKED_MAN_MAX_AGGRESSION, 0.05f);
    SetRange(&KF_MARKED_MAN_MIN_AGGRESSION, 0.0f, 1.0f);
    SetRange(&KF_MARKED_MAN_MAX_AGGRESSION, 0.0f, 1.0f);

    RegisterVariable(&mpAIModule->mbHighTakenDownPenalty, "Easy mode");
    RegisterVariable(&mbDrawCarUnderSection, "Draw section under car");
    RegisterFunction(&DeactiveateDriversCallback, mpAIModule, "Turn Drivers On / Off");
    RegisterVariable(&msbDriversStayStill, "Drivers stay still");
    RegisterVariable(&msbDriversMaxAggression, "Drivers Max Aggression");
    RegisterVariable(&mbDrawDestinationVector, "Draw vector to destination");
    RegisterVariable(&mbDrawAggressiveTargetPoints, "Draw aggression target pos");
    RegisterVariable(&mbDrawAggressiveWarning, "Draw aggression warning");
    RegisterVariable(&mbDrawAICarRoute, "Draw current route");
    RegisterVariable(&mbDrawCurrentSection, "Draw current section");
    RegisterVariable(&mbDrawResetOnTrackSection, "Draw reset on track section");
    RegisterVariable(&miCurrentAICar, "Current AI Car");
    RegisterVariable(&mbDrawRacingLines, "Draw Racing Lines");
    RegisterVariable(&mbDrawHNGMap, "Draw Hard No Go Map");
    RegisterVariable(&mbDrawPortalTargets, "Draw Portal Targets");
    RegisterVariable(&mbDrawDirectVector, "Draw Direct Driving Vector");
    RegisterVariable(&mbDrawControlData, "Draw car control data");
    RegisterVariable(&mbDrawNearbyVehicles, "Draw nearby traffic");
    RegisterVariable(&mbDrawCarIndices, "Draw car indices");
    RegisterVariable(&mbDrawFinishDebugData, "Draw finsih debug data");
    RegisterVariable(&mbDrawDriftingDebug, "Draw drifting debug");
    RegisterVariable(&mbAlwaysWantToDrift, "Always want to drift");
    RegisterVariable(&mbShowDriftTarget, "Show driving fan");
    RegisterVariable(&mfCruisingSpeed, "Crusing Speed");

    RegisterVariable(&mpAIModule->mbDoAggressiveDriving, "Feature switches", "Aggressive Driving");
    RegisterVariable(&mpAIModule->mbDoInRangeCatchup, "Feature switches", "In range catchup");
    RegisterVariable(&mpAIModule->mbDoOutOfRangeCatchup, "Feature switches", "Out of range catchup");

    mPIDCoefficientsGraph.Prepare();
    RegisterVariable(&mPIDDebugData.mfPCoefficient, "PID", "Coeff P");
    RegisterVariable(&mPIDDebugData.mfICoefficient, "PID", "Coeff I");
    RegisterVariable(&mPIDDebugData.mfDCoefficient, "PID", "Coeff D");
    AddMenuItem("PID/Coefficient Graph", &mPIDCoefficientsGraph);
    mPIDCoefficientsGraph.AddFloat(&mPIDDebugData.mfPCoefficient);
    mPIDCoefficientsGraph.AddFloat(&mPIDDebugData.mfICoefficient);
    mPIDCoefficientsGraph.AddFloat(&mPIDDebugData.mfDCoefficient);

    mSteerAngleVsPIDOutputGraph.Prepare();
    RegisterVariable(&mpAIModule->maAIDrivers[0].mfCalculatedSteeringAngle, "PID", "Error (steer)");
    RegisterVariable(&mpAIModule->maAIDrivers[0].mfPIDOutput, "PID", "PID Output 1");
    AddMenuItem("PID/SteerAngle vs PID Graph", &mSteerAngleVsPIDOutputGraph);
    mSteerAngleVsPIDOutputGraph.AddFloat(&KF_ZERO_FLOAT);
    mSteerAngleVsPIDOutputGraph.AddFloat(&KF_MINUS_ONE_FLOAT);
    mSteerAngleVsPIDOutputGraph.AddFloat(&KF_ONE_FLOAT);
    mSteerAngleVsPIDOutputGraph.AddFloat(&mpAIModule->maAIDrivers[0].mfCalculatedSteeringAngle);
    mSteerAngleVsPIDOutputGraph.AddFloat(&mPIDDebugData.mfPCoefficient);

    SetRange(&miCurrentAICar, 0, KI_MAX_OUT_OF_RANGE_RACE_CARS - 1);
    RegisterVariable(&mbDrawChevrons, "Legacy", "Draw chevrons");
    RegisterVariable(&RacingLineGenerator::mbDrawAvoidanceDebug, "Legacy", "Draw avoidance debug");
}

// The label column, then one column per active AI car (up to eight): indices, range state, speeds,
// route state, behaviour, aggression, position, sections, timers and, behind their toggles, the
// speed-calculation and personality values. The player car's column is green, the in-range car
// nearest the player white, other in-range cars red and out-of-range cars cyan.
void AIDebugComponent::DrawAIStatesTable(CgsDev::Debug2DImmediateRender* lpDisplay)
{
    CgsDev::SimpleStrStream lStrStream;                                                // DWARF :576

    EGlobalRaceCarIndex     lGlobalRaceCarIndex;                                       // DWARF :577
    f32                     lfBestDistToPlayer   = FLT_MAX;                            // DWARF :578
    EGlobalRaceCarIndex     leClosestCarToPlayer = E_GLOBAL_RACE_CAR_INDEX_COUNT;      // DWARF :579
    s32                     liCarCount           = 0;                                  // DWARF :580

    for (lGlobalRaceCarIndex = E_GLOBAL_RACE_CAR_INDEX_0; lGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT; lGlobalRaceCarIndex++)
    {
        AICar* lpAICar = mpAIModule->GetAICar(lGlobalRaceCarIndex);
        if (lpAICar->IsActive() && lpAICar->GetState() == E_AI_CAR_STATE_IN_RANGE && !lpAICar->IsPlayerCar())   // PS3 :587
        {
            f32 lfDist2Player = rw::math::vpu::Magnitude(mpAIModule->GetPlayerCar()->GetPosition() - lpAICar->GetPosition());   // DWARF :589

            if (lfDist2Player < lfBestDistToPlayer)                                    // :591
            {
                lfBestDistToPlayer   = lfDist2Player;
                leClosestCarToPlayer = lGlobalRaceCarIndex;
            }
        }
    }

    StateTableBegin();
    StateTableDrawEntry(lpDisplay, "Global Index", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Active Index", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "State", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Opponent index", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Speed", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Desired speed", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Racing line", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Route status", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Current checkpoint", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Behaviour", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Route finding style", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Route finding modifiers", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Speed matching", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Distance to player", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Misc state", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Aggression level", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Aggression", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Position", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Current section", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Next route section", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Destination section", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Distance to checkpoint", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Buzz time", KU_STATE_TEXT_COLOUR);
    StateTableDrawEntry(lpDisplay, "Wrong way time", KU_STATE_TEXT_COLOUR);
    if (mbDrawSpeedCalculationStateOnTable)
    {
        StateTableDrawEntry(lpDisplay, "Hard shoulder speed", KU_STATE_TEXT_COLOUR);
        StateTableDrawEntry(lpDisplay, "Proximity speed", KU_STATE_TEXT_COLOUR);
        StateTableDrawEntry(lpDisplay, "Cornering speed", KU_STATE_TEXT_COLOUR);
        StateTableDrawEntry(lpDisplay, "Fan Lerp", KU_STATE_TEXT_COLOUR);
        StateTableDrawEntry(lpDisplay, "Top Speed", KU_STATE_TEXT_COLOUR);
        StateTableDrawEntry(lpDisplay, "Accelerator", KU_STATE_TEXT_COLOUR);
    }
    if (mbDrawrPersonalityOnTable)
    {
        StateTableDrawEntry(lpDisplay, "Personality aggression", KU_STATE_TEXT_COLOUR);
        StateTableDrawEntry(lpDisplay, "Personality speed", KU_STATE_TEXT_COLOUR);
        StateTableDrawEntry(lpDisplay, "Personality skill", KU_STATE_TEXT_COLOUR);
        StateTableDrawEntry(lpDisplay, "Personality overtake", KU_STATE_TEXT_COLOUR);
    }

    for (lGlobalRaceCarIndex = E_GLOBAL_RACE_CAR_INDEX_0; lGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT; lGlobalRaceCarIndex++)
    {
        if (liCarCount >= KI_MAX_ACTIVE_RACE_CARS)
        {
            break;
        }

        AICar* lpAICar = mpAIModule->GetAICar(lGlobalRaceCarIndex);                    // DWARF :654
        AIDriver* lpDriver = NULL;                                                     // DWARF :655
        if (!lpAICar->IsActive())                                                      // PS3 :658
        {
            continue;
        }

        if (lpAICar->GetState() == E_AI_CAR_STATE_IN_RANGE)                            // :664
        {
            lpDriver = lpAICar->GetDriver();
        }

        ++liCarCount;
        StateTableNextColumn();

        rw::RGBA lColour;   // DWARF :674 RGBA
        if (lpAICar->mbIsPlayer)
        {
            lColour = rw::RGBA(64, 196, 64, 255);
        }
        else if (leClosestCarToPlayer == lGlobalRaceCarIndex)
        {
            lColour = rw::RGBA(220, 220, 220, 255);
        }
        else if (lpAICar->meCarState == E_AI_CAR_STATE_IN_RANGE)
        {
            lColour = rw::RGBA(255, 96, 64, 255);
        }
        else
        {
            lColour = rw::RGBA(196, 196, 64, 255);
        }

        // Global index
        lStrStream.Reset();
        lStrStream << static_cast<s32>(lGlobalRaceCarIndex);
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        // Active index
        lStrStream.Reset();
        if (lpDriver != 0)
        {
            lStrStream << lpDriver->GetRelatedActiveCarIndex();
        }
        else
        {
            lStrStream << "Invalid";
        }
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        // State
        lStrStream.Reset();
        if (lpAICar->GetState() == E_AI_CAR_STATE_IN_RANGE)                            // PS3 :711
        {
            lStrStream << "InRange ";
        }
        else
        {
            lStrStream << "OutOfRange ";
        }
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        // Opponent index
        lStrStream.Reset();
        lStrStream << static_cast<s32>(lpAICar->GetOpponentIndex());
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        // Speed
        lStrStream.Reset();
        if (lpAICar->IsCrashing())
        {
            lStrStream << "Crashing";
        }
        else
        {
            lStrStream << lpAICar->GetSpeed() * CgsCore::KF_MPS_TO_MPH << "mph";
        }
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        // Desired speed
        lStrStream.Reset();
        lStrStream << lpAICar->GetDesiredSpeed() * CgsCore::KF_MPS_TO_MPH << "mph";
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        // Racing line
        lStrStream.Reset();
        if (lpDriver != 0)
        {
            if (lpDriver->mbIsRacingLineInitialised)                                   // :747
            {
                lStrStream << "Valid";
            }
            else
            {
                lStrStream << "Invalid";
            }
        }
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        // Route status
        lStrStream.Reset();
        const Route* lpRoute = lpAICar->GetRoute();
        if (lpAICar->HasValidRoute())
        {
            switch (lpRoute->GetStatus())
            {
            case Route::E_STATUS_COMPLETE: lStrStream << "Complete"; break;
            case Route::E_STATUS_PARTIAL:  lStrStream << "Partial";  break;
            case Route::E_STATUS_BLOCKED:  lStrStream << "Blocked";    break;
            default:                       lStrStream << "Unknown";  break;
            }
            lStrStream << " (" << lpRoute->GetNodeCount() << ")";
        }
        else
        {
            lStrStream << "Invalid ";
            if (lpRoute->GetStatus() == Route::E_STATUS_BLOCKED)
            {
                lStrStream << "Blocked ";
            }
        }
        if (lpAICar->NeedsNewRoute())
        {
            lStrStream << "NeedsNew ";
        }
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        // Current checkpoint
        lStrStream.Reset();
        lStrStream << lpAICar->GetCurrentCheckpoint();
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        // Behaviour
        StateTableDrawEntry(lpDisplay, KAPC_BEHAVIOUR[lpAICar->meBehaviour], lColour);

        // Route finding style
        lStrStream.Reset();
        lStrStream << KAAC_ROUTE_FINDING_STYLE[lpAICar->GetRouteFindingStyle()];
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        // Route finding modifiers
        lStrStream.Reset();
        if (lpAICar->HasBlockCheckpoints())
        {
            lStrStream << "Block ";
        }
        else
        {
            if (lpAICar->WantsAlternativeRoute())
            {
                lStrStream << "Deviate ";
            }
            if (lpAICar->UseAIShortcuts())
            {
                lStrStream << "Shortcuts ";
            }
        }
        if (lpAICar->GetRouteFindingStyle() == E_ROUTE_FINDING_FREE_ROAM)
        {
            lStrStream << "FreeRoam";
        }
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        // Speed matching (the speed selection method)
        StateTableDrawEntry(lpDisplay, KAAC_SPEED_SELECTION_METHOD[lpAICar->meSpeedSelectionMethod], lColour);

        // Distance to player
        lStrStream.Reset();
        lStrStream << lpAICar->GetDistanceToPlayer() << "m ";
        if (lpAICar->IsAheadOfPlayer())                                                // PS3 :845
        {
            lStrStream << "Ahead";
        }
        else
        {
            lStrStream << "Behind";
        }
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        // Misc state
        lStrStream.Reset();
        if (lpDriver != 0)
        {
            if (lpDriver->mfBrake > 0.1f)
            {
                lStrStream << "Brake ";
            }
            if (lpDriver->mbBoosting)
            {
                lStrStream << "Boost ";
            }
            if (lpAICar->mbIsDrifting)
            {
                if (lpDriver->mbWantToExitDrift)                                       // :870
                {
                    lStrStream << "Exit drift ";
                }
                else
                {
                    lStrStream << "Drift ";
                }
            }
            if (lpAICar->IsCrashing())
            {
                lStrStream << "Crash ";
            }
        }
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        // Aggression level
        lStrStream.Reset();
        lStrStream << lpAICar->mAggressiveness.GetAggressionLevel();
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        // Aggression
        lStrStream.Reset();
        if (lpDriver != 0)
        {
            lStrStream << KAPC_AGGRESSION_STATE_NAMES[lpDriver->GetAggression()->GetAggressionState()];
        }
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        // Position
        const Vector3 lv3Position = lpAICar->GetPosition();
        lStrStream.Reset();
        lStrStream << static_cast<s32>(lv3Position.GetX().GetFloat()) << "," << static_cast<s32>(lv3Position.GetY().GetFloat()) << "," << static_cast<s32>(lv3Position.GetZ().GetFloat());
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        // Current section
        if (lpAICar->muBestSectionIndex == 0x7FFF)
        {
            StateTableDrawEntry(lpDisplay, "Invalid", lColour);
        }
        else
        {
            lStrStream.Reset();
            lStrStream << static_cast<s32>(lpAICar->muBestSectionIndex);
            StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);
        }

        // Next route section
        if (GetNextNextRouteSectionIndex(lpAICar) == 0x7FFF)
        {
            StateTableDrawEntry(lpDisplay, "Invalid", lColour);
        }
        else
        {
            lStrStream.Reset();
            lStrStream << static_cast<s32>(GetNextNextRouteSectionIndex(lpAICar));
            StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);
        }

        // Destination section
        if (lpAICar->GetDestinationSectionIndex() != 0x7FFF)
        {
            lStrStream.Reset();
            lStrStream << static_cast<s32>(lpAICar->GetDestinationSectionIndex());
            StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);
        }
        else
        {
            StateTableDrawEntry(lpDisplay, "Invalid", lColour);
        }

        // Distance to checkpoint
        lStrStream.Reset();
        if (lpAICar->mfDistanceToCheckpoint != BrnWorld::KF_INVALID_DISTANCE)          // 0x82F302F4
        {
            lStrStream << lpAICar->mfDistanceToCheckpoint << "m";
        }
        else
        {
            lStrStream << "Invalid";
        }
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        // Buzz time
        lStrStream.Reset();
        lStrStream << mpAIModule->mBuzzBy.GetBuzzFrequency(lpAICar) << "s";
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        // Wrong way time
        lStrStream.Reset();
        lStrStream << lpAICar->mfWrongWayTime << "s";
        StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

        if (mbDrawSpeedCalculationStateOnTable && lpDriver != 0)
        {
            lStrStream.Reset();
            lStrStream << lpDriver->mfTopSpeed * CgsCore::KF_MPS_TO_MPH << "mph";
            StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

            lStrStream.Reset();
            lStrStream << lpDriver->mfAccelerator;
            StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);
        }

        if (mbDrawrPersonalityOnTable)
        {
            lStrStream.Reset();
            lStrStream << lpAICar->mAggressiveness.GetAggressionLevel();
            StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);

            lStrStream.Reset();
            lStrStream << lpAICar->mAggressiveness.GetProximityToSpeedMatch();
            StateTableDrawEntry(lpDisplay, lStrStream.GetBuffer(), lColour);
        }
    }
}

// Over each active AI-driven car, one line with whichever per-car read-outs are toggled on,
// shrinking with distance from the player. A player car in the junkyard just says so.
void AIDebugComponent::DrawAIStatesOnCar(CgsDev::Debug3DImmediateRender* lpDisplay)
{
    for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;         // DWARF :1010
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         leActiveRaceCarIndex++)
    {
        const AIDriver* lpAIDriver = mpAIModule->GetAIDriver(leActiveRaceCarIndex);    // DWARF :1015

        if (lpAIDriver->IsActive())                                                    // PS3 :1017
        {
            const AICar* lpAICar = lpAIDriver->GetCar();                               // DWARF :1019

            if (lpAICar->IsPlayerCar())                                                // :1021
            {
                if (lpAICar->IsInJunkYard())                                           // :1023
                {
                    CgsDev::SimpleStrStream lStrStream;                                // DWARF :1027
                    lStrStream << "In Junk Yard ";
                    lpDisplay->DrawText(lpAICar->GetPosition(), lStrStream.GetBuffer(), 32.0f, rw::RGBA(255, 64, 64, 255));   // :1031
                }
            }
            else
            {
                CgsDev::SimpleStrStream lStrStream;                                    // DWARF :1036

                if (mbDrawProximityOnCar)                                              // :1039
                {
                    lStrStream << "prox " << lpAICar->GetProximityIndex() << " ";      // :1041
                }

                if (mbDrawBehaviourOnCar)                                              // :1045
                {
                    lStrStream << KAPC_BEHAVIOUR[lpAICar->meBehaviour] << " ";         // :1047
                }

                if (mbDrawSpeedOnCar)                                                  // :1051
                {
                    lStrStream << lpAICar->GetSpeed() * CgsCore::KF_MPS_TO_MPH << "mph ";   // :1053
                }

                if (mbDrawFanModeOnCar)                                                // :1057
                {
                    lStrStream << KAPC_BIAS_NAMES[lpAIDriver->mSteeringFan.meBiasMode] << " ";   // :1059
                }

                if (mbDrawAggressionStateOnCar)                                        // :1063
                {
                    lStrStream << KAPC_AGGRESSION_STATE_NAMES[lpAIDriver->mAggression.GetAggressionState()] << " ";   // :1065

                    if (lpAIDriver->mAggression.GetAggressionState() == E_AI_AGGRESSION_STATE_DROP_BACK_TO_SLAM)   // :1066
                    {
                        lStrStream << lpAIDriver->mAggression.GetLeadingSeparation(lpAIDriver->mAggression.mpCar, lpAIDriver->mAggression.mpTargetCar)
                                   << " ";                                             // :1068
                    }
                }

                if (mbDrawAggressionLevelOnCar)                                        // :1073
                {
                    lStrStream << lpAICar->mAggressiveness.GetAggressionLevel() << " ";   // :1075
                }

                if (mbDrawPersonalityTypeOnCar)                                        // :1079
                {
                    lStrStream << KAPC_PERSONALITY_TYPE_NAMES[lpAICar->mePersonalityType] << " ";   // :1081
                }

                if (mbDrawScheduleOffsetOnCar)                                         // :1085
                {
                    lStrStream << lpAICar->GetScheduleOffset(E_GRAPH_TYPE_AHEAD) << "/" << lpAICar->GetScheduleOffset(E_GRAPH_TYPE_BEHIND);   // :1087
                }

                if (mbDrawInvulnerabilityOnCar)                                        // :1091
                {
                    lStrStream << lpAIDriver->IsInvulnerable();
                }

                if (mbDrawPlayerSlowSpeedTimeOnCar)                                    // :1097
                {
                    lStrStream << lpAIDriver->mfPlayerSlowSpeedTime;                   // :1099
                }

                if (mbDrawSpeedMatchingOnCar)                                          // :1103
                {
                    lStrStream << KAPC_SPEED_MATCHING_NAMES[lpAIDriver->mAggression.meSpeedMatchType] << " ";   // :1105
                }

                // DWARF :1108
                f32 lfFontSize = 18.0f /* 0x82009B9C */ - rw::math::vpu::Clamp(lpAICar->GetDistanceToPlayer() * 0.1f /* 0x820C424C */, 0.0f, 10.0f /* 0x820C4150 */);
                lpDisplay->DrawText(lpAICar->GetPosition(), lStrStream.GetBuffer(), lfFontSize, rw::RGBA(255, 64, 64, 255));   // :1110
            }
        }
    }
}

// ARTIST827735D8: a box on the current car (lifted by KF_CAR_YOFFSET) and its route as line segments
// between the nodes (lifted by KF_ROUTE_YOFFSET), the next node's segment in the racing-line colour
// (DWARF :1130..:1148 locals; the lifts through VecFloatRef<Y> + float and SetY).
void AIDebugComponent::DrawAICarRoute(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    Vector3 lRouteOffset(0.0f, KF_ROUTE_YOFFSET, 0.0f);                                // DWARF :1130
    const AICar* lpAICar = &mpAIModule->maAICars[miCurrentAICar];                      // DWARF :1131
    const Route* lpRoute = lpAICar->GetRoute();                                        // DWARF :1132
    Vector3 lPreviousPosition(0.0f, 0.0f, 0.0f);                                       // DWARF :1133
    Vector3 lPosition = lpAICar->GetPosition();                                        // DWARF :1134
    lPosition.SetY(lPosition.GetY() + KF_CAR_YOFFSET);
    lpDisplay->DrawSolidBox(lPosition + K_CURRENT_CAR_SIZE, lPosition - K_CURRENT_CAR_SIZE, KU_CURRENT_CAR_COLOUR);   // PS3 :1139

    s32 liNodeIndex;                                                                   // DWARF :1142

    for (liNodeIndex = 0; liNodeIndex < lpRoute->GetNodeCount(); ++liNodeIndex)    // :1144
    {
        const RouteNode* lpNode = lpRoute->GetNode(liNodeIndex);
        Vector3 lPosition = lpNode->GetPositionWithZeroY();                        // :1148
        lPosition.SetY(lPosition.GetY() + KF_ROUTE_YOFFSET);

        if (liNodeIndex != 0)                                                          // :1152
        {
            if (liNodeIndex == lpAICar->miNextRouteNodeIndex)                          // :1154
            {
                lpDisplay->DrawLine(lPreviousPosition, lPosition, KU_RACING_LINE_COLOUR1);   // :1156
            }
            else
            {
                lpDisplay->DrawLine(lPreviousPosition, lPosition, KU_ROUTE_LINE_COLOUR);     // :1160
            }
        }

        lPreviousPosition = lPosition;
    }
}

// ARTIST8278BAC8: draw at most two route sections starting at the current node. DWARF BrnAIDebugComponent.cpp:1180..:1201
// lists the locals (lpAICar, liStartRouteNode, liNumNodesAvailable, liEndRouteNode, the u16 luNodeIndex, and per node
// lpRouteNode, lbPlayerSection, lpAISection) and the calls (HasValidRoute, GetNextRouteNodeIndex, vpu::Min<int>, GetNode,
// GetBestSectionIndex, GetAISection, DrawAllSectionData); ARTIST's loop index is the u16 (clrlwi r30, r11, 16 after +1).
void AIDebugComponent::DrawAICarSection(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    const AICar* lpAICar = &mpAIModule->maAICars[miCurrentAICar];                      // :1180
    if (lpAICar->HasValidRoute())
    {
        const s32 liStartRouteNode = lpAICar->GetNextRouteNodeIndex();                 // :1188
        const s32 liNumNodesAvailable = lpAICar->GetRoute()->GetNodeCount() - liStartRouteNode; // :1189
        const s32 liEndRouteNode = liStartRouteNode +
                                   rw::math::vpu::Min<s32>(liNumNodesAvailable, KI_NUM_SECTIONS_DISPLAYED); // :1190
        for (u16 luNodeIndex = static_cast<u16>(liStartRouteNode); luNodeIndex < liEndRouteNode; luNodeIndex++) // :1191
        {
            const RouteNode* lpRouteNode = lpAICar->GetRoute()->GetNode(luNodeIndex);  // :1198
            const bool lbPlayerSection = lpRouteNode->GetSectionIndex() == lpAICar->GetBestSectionIndex(); // :1199
            const AISection* lpAISection = mpAISectionsData->GetAISection(lpRouteNode->GetSectionIndex()); // :1201
            BrnAIDebugUtils::DrawAllSectionData(lpDisplay, lpAISection, lbPlayerSection);
        }
    }
}

// ARTIST827671C8: draw the current car's reset-on-track section: the line between its two portals and
// a box on each (DWARF :1220..:1226 locals; the four extents are Vector3 temporaries).
void AIDebugComponent::DrawResetOnTrackAISection(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    const AICar* lpAICar = &mpAIModule->maAICars[miCurrentAICar];                       // :1220
    if (lpAICar->GetResetOnTrackSectionIndex() != 0x7FFF)
    {
        const AISection* lpAISection = mpAISectionsData->GetAISection(lpAICar->GetResetOnTrackSectionIndex()); // :1224
        Vector3 lStartPortalPosition = lpAISection->GetPortal(lpAICar->GetResetOnTrackStartPortal())->GetPosition(); // :1225
        Vector3 lEndPortalPosition = lpAISection->GetPortal(lpAICar->GetResetOnTrackEndPortal())->GetPosition();     // :1226
        lpDisplay->DrawLine(lStartPortalPosition, lEndPortalPosition, rw::RGBA(255, 255, 0, 255));
        lpDisplay->DrawSolidBox(lStartPortalPosition - Vector3(3.0f, 3.0f, 3.0f),
                                lStartPortalPosition + Vector3(3.0f, 3.0f, 3.0f), rw::RGBA(255, 0, 0, 255));
        lpDisplay->DrawSolidBox(lEndPortalPosition - Vector3(0.25f, 0.25f, 0.25f),
                                lEndPortalPosition + Vector3(0.25f, 0.25f, 0.25f), rw::RGBA(0, 0, 255, 255));
    }
}

// ARTIST82773798: the cached portal targets are plotted at car height plus eight.
void AIDebugComponent::DrawPortalTargets(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    for (s32 liDriverIndex = 0; liDriverIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; liDriverIndex++)   // DWARF :1286
    {
        AIDriver* lpDriver = &mpAIModule->maAIDrivers[liDriverIndex];                  // DWARF :1290

        if (lpDriver->mbIsActive && lpDriver->mbIsRacingLineInitialised)               // PS3 :1293
        {
            s32 liTargetIndex;                                                         // DWARF :1298
            f32 lfCarY = lpDriver->mpCar->GetPosition().Y() + 8.0f /* 0x820C41E0 */;   // DWARF :1300

            for (liTargetIndex = lpDriver->mRacingLine.mFirstSectionInCache; liTargetIndex < lpDriver->mRacingLine.mLastSectionInCache; liTargetIndex++)   // :1302
            {
                SectionData* lpCurrentSectionData = lpDriver->mRacingLineGenerator.GetSectionPointer(&lpDriver->mRacingLine, liTargetIndex);   // DWARF :1304
                Vector3 lPosition(lpCurrentSectionData->GetSectionExit().GetX(), lfCarY, lpCurrentSectionData->GetSectionExit().GetY());   // DWARF :1306

                lpDisplay->DrawSolidSphere(lPosition, 2.0f, KU_ROUTE_LINE_COLOUR);     // :1310
            }
        }
    }
}

// ARTIST8277F228: draw the first portal of each driver's final route section to its car.
void AIDebugComponent::DrawDirectDestinationVector(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    for (s32 liDriverIndex = 0; liDriverIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; liDriverIndex++)   // DWARF :1376
    {
        AIDriver* lpDriver = &mpAIModule->maAIDrivers[liDriverIndex];                  // DWARF :1380

        if (lpDriver->mpCar != NULL && lpDriver->mpCar->HasRouteWithMoreThanOneNode())   // PS3 :1381
        {
            const u16 luLastSectionIndex = lpDriver->mpCar->GetSectionIndexOfLastSectionInRoute();   // DWARF :1387
            const Vector3 lDestinationPos =
                mpAIModule->GetAISectionsData()->GetAISection(luLastSectionIndex)->GetPortal(0)->GetPosition();   // DWARF :1389
            const Vector3 lCarPos = lpDriver->mpCar->GetPosition();                 // DWARF :1390

            lpDisplay->DrawLine(lDestinationPos, lCarPos, KU_DRIVER_TARGET_LINE_COLOUR);   // :1392
        }
    }
}

// ARTIST827738F8: each active driver's steering target and ground-plane velocity as lines from its
// car (DWARF :1408..:1436 locals; the SDK Normalize and the VecFloat operators).
void AIDebugComponent::DrawCarControlData(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    for (s32 liDriverIndex = 0; liDriverIndex < KI_MAX_ACTIVE_RACE_CARS; ++liDriverIndex)
    {
        AIDriver* lpDriver = &mpAIModule->maAIDrivers[liDriverIndex];                  // :1412
        if (lpDriver->mpCar)
        {
            Vector3 lCarPos = lpDriver->mpCar->GetPosition();                         // :1417
            Vector3 lLineStart = lCarPos;                                             // :1418
            Vector3 lLineEnd;                                                         // :1419
            if (lpDriver->mbIsActive && lpDriver->mbIsRacingLineInitialised)
            {
                Vector3 lTargetVector = rw::math::vpu::Normalize(lpDriver->GetDirectVector3D()); // :1429
                lLineEnd = lLineStart + lTargetVector * KF_AT_DISPLAY_VECTOR_LENGTH;
                lpDisplay->DrawLine(lLineStart, lLineEnd, KU_DRIVER_TARGET_LINE_COLOUR);

                Vector3 lVelocityVector = lpDriver->mpCar->GetVelocity();             // :1436
                lVelocityVector.SetY(0.0f);
                lVelocityVector = rw::math::vpu::Normalize(lVelocityVector);
                lLineEnd = lLineStart + lVelocityVector * KF_AT_DISPLAY_VECTOR_LENGTH;
                lpDisplay->DrawLine(lLineStart, lLineEnd, KU_VELOCITY_LINE_COLOUR);
            }
        }
    }
}

// ARTIST82773B48: active fighting drivers with an aggression target draw both primitives
// (DWARF :1458..:1472 locals).
void AIDebugComponent::DrawAggressiveTargetPoints(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    for (s32 liDriverIndex = 0; liDriverIndex < KI_MAX_ACTIVE_RACE_CARS; ++liDriverIndex)
    {
        const AIDriver* lpDriver = &mpAIModule->maAIDrivers[liDriverIndex];            // :1462
        if (lpDriver->mbIsActive && lpDriver->GetCar()->meBehaviour == E_AI_BEHAVIOUR_FIGHTING &&
            lpDriver->mAggression.mbTargetPosValid)
        {
            Vector3 lCarPos = lpDriver->GetCar()->GetPosition();                       // :1471
            Vector3 lTargetPos = lpDriver->mAggression.mTargetPos;                     // :1472
            lpDisplay->DrawSphere(lTargetPos, 1.5f, KU_AGGRESSIVE_COLOUR);
            lpDisplay->DrawLine(lCarPos, lTargetPos, KU_AGGRESSIVE_COLOUR);
        }
    }
}

// ARTIST82773C18: warn over the targeted car while the fighting driver is in its slam state
// (DWARF :1492..:1506 locals; the target's height through VecFloatRef<Y> + float and SetY).
void AIDebugComponent::DrawAggressiveWarning(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    for (s32 liDriverIndex = 0; liDriverIndex < KI_MAX_ACTIVE_RACE_CARS; ++liDriverIndex)
    {
        const AIDriver* lpDriver = &mpAIModule->maAIDrivers[liDriverIndex];            // :1496
        if (lpDriver->mbIsActive && lpDriver->GetCar()->meBehaviour == E_AI_BEHAVIOUR_FIGHTING &&
            lpDriver->mAggression.meAggressionState == E_AI_AGGRESSION_STATE_ATTACK_SLAM &&
            lpDriver->mAggression.mpTargetCar)
        {
            Vector3 lTargetPos = lpDriver->mAggression.mpTargetCar->GetPosition();     // :1506
            lTargetPos.SetY(lTargetPos.GetY() + 2.0f);
            lpDisplay->DrawText(lTargetPos, "DANGER", 40.0f, KU_AGGRESSIVE_COLOUR);
        }
    }
}

// ARTIST82773D28 (export hole): four nearby-vehicle boundary lines at car height + 0.3.
void AIDebugComponent::DrawNearbyVehicles(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    s32 liDriverIndex;                                                                 // DWARF :1527

    for (liDriverIndex = 0; liDriverIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; liDriverIndex++)
    {
        AIDriver* lpDriver = &mpAIModule->maAIDrivers[liDriverIndex];                  // DWARF :1531

        if (lpDriver->mpCar != NULL)                                                   // PS3 :1533
        {
            Vector3 lCarPos = lpDriver->mpCar->GetPosition();                          // DWARF :1538, not read
            s32 liTrafficIndex;                                                        // DWARF :1539

            for (liTrafficIndex = 0; liTrafficIndex < lpDriver->mNearbyVehicles.GetCount(); liTrafficIndex++)   // :1541
            {
                NearbyVehicle* lpTraffic = lpDriver->mNearbyVehicles.GetVehiclePointer(liTrafficIndex);   // DWARF :1543
                Vector2 laLineEnds2D[2];                                               // DWARF :1544
                Vector3 laLineEnds[2];                                                 // DWARF :1545

                lpTraffic->maHNGLines[0].GetVert(0, laLineEnds2D[0]);                   // :1550
                lpTraffic->maHNGLines[0].GetVert(1, laLineEnds2D[1]);
                Convert2DVectorTo3D(laLineEnds2D[0], lpDriver->GetCar()->GetPosition().Y() + 0.3f /* 0x82004740 */, laLineEnds[0]);   // :1552
                Convert2DVectorTo3D(laLineEnds2D[1], lpDriver->GetCar()->GetPosition().Y() + 0.3f, laLineEnds[1]);
                lpDisplay->DrawLine(laLineEnds[0], laLineEnds[1], KU_TRAFFIC_LINE_COLOUR);   // :1555

                lpTraffic->maHNGLines[1].GetVert(0, laLineEnds2D[0]);                   // :1557
                lpTraffic->maHNGLines[1].GetVert(1, laLineEnds2D[1]);
                Convert2DVectorTo3D(laLineEnds2D[0], lpDriver->GetCar()->GetPosition().Y() + 0.3f /* 0x82004740 */, laLineEnds[0]);   // :1559
                Convert2DVectorTo3D(laLineEnds2D[1], lpDriver->GetCar()->GetPosition().Y() + 0.3f, laLineEnds[1]);
                lpDisplay->DrawLine(laLineEnds[0], laLineEnds[1], KU_TRAFFIC_LINE_COLOUR);   // :1562

                lpTraffic->maHNGLines[2].GetVert(0, laLineEnds2D[0]);                   // :1564
                lpTraffic->maHNGLines[2].GetVert(1, laLineEnds2D[1]);
                Convert2DVectorTo3D(laLineEnds2D[0], lpDriver->GetCar()->GetPosition().Y() + 0.3f /* 0x82004740 */, laLineEnds[0]);   // :1566
                Convert2DVectorTo3D(laLineEnds2D[1], lpDriver->GetCar()->GetPosition().Y() + 0.3f, laLineEnds[1]);
                lpDisplay->DrawLine(laLineEnds[0], laLineEnds[1], KU_TRAFFIC_LINE_COLOUR);   // :1569

                lpTraffic->maHNGLines[3].GetVert(0, laLineEnds2D[0]);                   // :1571
                lpTraffic->maHNGLines[3].GetVert(1, laLineEnds2D[1]);
                Convert2DVectorTo3D(laLineEnds2D[0], lpDriver->GetCar()->GetPosition().Y() + 0.3f /* 0x82004740 */, laLineEnds[0]);   // :1573
                Convert2DVectorTo3D(laLineEnds2D[1], lpDriver->GetCar()->GetPosition().Y() + 0.3f, laLineEnds[1]);
                lpDisplay->DrawLine(laLineEnds[0], laLineEnds[1], KU_TRAFFIC_LINE_COLOUR);   // :1576
            }
        }
    }
}

void AIDebugComponent::StateTableBegin()
{
    mfStateTableX = KF_STATE_TABLE_X;
    mfStateTableY = KF_STATE_TABLE_Y;
}

// One cell of the state table at the running cursor, every other row dimmed to two thirds (and
// made opaque), then the cursor moves down a row.
void AIDebugComponent::StateTableDrawEntry(CgsDev::Debug2DImmediateRender* lpDisplay, const char* lpcText, rw::RGBA lColour)
{
    const s32 liRow = static_cast<s32>(mfStateTableY / KF_STATE_TABLE_SPACING_Y);
    if (liRow % 2 == 0)
    {
        lColour = rw::RGBA(lColour.GetRed() * 2 / 3, lColour.GetGreen() * 2 / 3, lColour.GetBlue() * 2 / 3, 255);
    }

    lpDisplay->DrawText(lpcText, mfStateTableX, mfStateTableY, KF_STATE_TABLE_FONT_SIZE, lColour);
    mfStateTableY += KF_STATE_TABLE_SPACING_Y;
}

// The header column is wider than the per-car columns (PS3 0x9B5854 folds the header step to 230).
void AIDebugComponent::StateTableNextColumn()
{
    if (mfStateTableX == KF_STATE_TABLE_X)
    {
        mfStateTableX += KF_STATE_TABLE_HEADER_SPACING_X;
    }
    else
    {
        mfStateTableX += KF_STATE_TABLE_SPACING_X;
    }
    mfStateTableY = KF_STATE_TABLE_Y;
}

// ARTIST827743A0: each active driver's index over its car ("%d", "%d*" while speed matching), in the
// aggressive colour while fighting (DWARF :1665..:1672 locals).
void AIDebugComponent::DrawCarIndices(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    for (s32 liDriverIndex = 0; liDriverIndex < KI_MAX_ACTIVE_RACE_CARS; ++liDriverIndex)
    {
        const AIDriver* lpDriver = &mpAIModule->maAIDrivers[liDriverIndex];            // :1670
        if (lpDriver->mbIsActive)
        {
            Vector3 lCarPos;                                                         // :1671
            lCarPos = lpDriver->GetCar()->GetPosition();
            char lacBuff[10];                                                          // :1672
            CgsCore::SPrintf(lacBuff, sizeof(lacBuff), "%d", liDriverIndex);
            if (lpDriver->GetCar()->meBehaviour == E_AI_BEHAVIOUR_FIGHTING)
            {
                if (lpDriver->mAggression.meSpeedMatchType != 0)
                {
                    CgsCore::SPrintf(lacBuff, sizeof(lacBuff), "%d*", liDriverIndex);
                }
                lpDisplay->DrawText(lCarPos, lacBuff, 40.0f, KU_AGGRESSIVE_COLOUR);
            }
            else
            {
                lpDisplay->DrawText(lCarPos, lacBuff, 24.0f, KU_STATE_TEXT_COLOUR);
            }
        }
    }
}

// ARTIST8278BBE0: draw alternate portals at junctions ahead of car zero.
void AIDebugComponent::DrawChevrons(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    const AICar* lpPlayerCar = &mpAIModule->maAICars[0];                               // DWARF :1718
    Vector3 lPlayerPos = lpPlayerCar->GetPosition();                                   // DWARF :1719
    Vector3 lPlayerAt = lpPlayerCar->GetDirection();                                   // DWARF :1720

    if (lpPlayerCar->HasValidRoute())
    {
        s32 liNodeIndex;                                                               // DWARF :1724
        const Route* lpRoute = lpPlayerCar->GetRoute();                                // DWARF :1725
        Vector3 lPrevNodePosition;                                                     // DWARF :1726
        lPrevNodePosition.SetZero();

        for (liNodeIndex = 0; liNodeIndex < lpRoute->GetNodeCount() - 1; liNodeIndex++)   // PS3 :1730
        {
            const RouteNode* lpNode = lpRoute->GetNode(liNodeIndex);                   // DWARF :1732
            const RouteNode* lpNextNode = lpRoute->GetNode(liNodeIndex + 1);           // DWARF :1733
            const AISection* lpAISection = mpAISectionsData->GetAISection(lpNode->GetSectionIndex());   // DWARF :1734

            if (lpAISection->GetPortalCount() > 2)                                     // :1736
            {
                for (u8 luPortalIndex = 0; luPortalIndex < lpAISection->GetPortalCount(); luPortalIndex++)   // DWARF :1738
                {
                    Vector3 lPortalMidPosition = lpAISection->GetPortal(luPortalIndex)->GetPosition();   // DWARF :1743
                    f32 lfDistFromEntrancePortal = rw::math::vpu::Magnitude(lPrevNodePosition - lPortalMidPosition);   // DWARF :1744

                    if (luPortalIndex != lpNode->GetPortalIndex() && lfDistFromEntrancePortal > 10.0f /* 0x820C4150 */)   // :1746
                    {
                        const BoundaryLine* lpBoundry;                                 // DWARF :1750
                        Vector2 lVert1;                                                // DWARF :1751
                        Vector2 lVert2;                                                // DWARF :1752
                        Vector2 lPortalDir2D;                                          // DWARF :1753
                        Vector3 lPortalDir3D;                                          // DWARF :1755
                        f32 lfAlphaProportion;                                         // DWARF :1756
                        s32 liAlpha;                                                   // DWARF :1757

                        if (lpAISection->GetPortal(luPortalIndex)->GetNumBoundryLines() == 0)   // :1760
                        {
                            continue;
                        }

                        const Vector3 lDirToChevron = lPortalMidPosition - lPlayerPos;   // DWARF :1766

                        if (rw::math::vpu::AngleBetweenVectors(lDirToChevron, lPlayerAt) * rw::math::fpu::RADIANS_TO_DEGREES > KF_RIGHT_ANGLE)   // :1768
                        {
                            continue;
                        }

                        lpBoundry = lpAISection->GetPortal(luPortalIndex)->GetBoundaryLine(0);   // :1774
                        CGS_ASSERT_AT(lpBoundry != NULL, "lpBoundry != NULL", CGS_ARTIST_FILE, 1778);

                        lpBoundry->GetVert(0, lVert1);
                        lpBoundry->GetVert(1, lVert2);
                        lPortalDir2D = lVert1 - lVert2;
                        lPortalDir3D.Set(lPortalDir2D.GetX(), 0.0f, lPortalDir2D.GetY());
                        lPortalDir3D = rw::math::vpu::Normalize(lPortalDir3D);

                        lfAlphaProportion = rw::math::vpu::Abs(rw::math::vpu::AngleBetweenVectors(lPortalDir3D, lPlayerAt) * rw::math::fpu::RADIANS_TO_DEGREES);   // :1792
                        CGS_ASSERT_AT(lfAlphaProportion <= KF_STRAIGHT_ANGLE, "lfAlphaProportion <= KF_STRAIGHT_ANGLE", CGS_ARTIST_FILE, 1796);

                        if (lfAlphaProportion > KF_RIGHT_ANGLE)                        // :1796
                        {
                            lfAlphaProportion = KF_STRAIGHT_ANGLE - lfAlphaProportion;   // :1798
                        }

                        lfAlphaProportion = lfAlphaProportion / KF_RIGHT_ANGLE;        // :1802
                        liAlpha = static_cast<s32>(static_cast<f32>(rw::math::vpu::Lerp(0.0f, 128.0f /* 0x820080E4 */, lfAlphaProportion)));   // :1804

                        DrawAISectionEdge(lpDisplay, lpAISection, luPortalIndex,       // :1810
                                          rw::math::vpu::Normalize(lpNextNode->GetPositionWithZeroY() - lpNode->GetPositionWithZeroY()), liAlpha);
                    }
                }
            }

            lPrevNodePosition = lpAISection->GetPortal(lpNode->GetPortalIndex())->GetPosition();   // :1815
        }
    }
}

// ARTIST8277F390: find section edges at this portal, then draw the direction marker.
void AIDebugComponent::DrawAISectionEdge(CgsDev::Debug3DImmediateRender* lpDisplay,
    const AISection* lpAISection, s32 liPortalIndex, Vector3 lRouteDirection, s32 liAlpha) const
{
    Vector3 lPortalCenter = lpAISection->GetPortal(static_cast<u8>(liPortalIndex))->GetPosition();   // DWARF :1850
    Vector2 lPortalCenter2D(lPortalCenter.X(), lPortalCenter.Z());                     // DWARF :1851
    Vector2 lRouteDirection2D(lRouteDirection.X(), lRouteDirection.Z());               // DWARF :1852

    for (s32 liCornerIndex = 0; liCornerIndex < KI_AI_SECTION_EDGES; liCornerIndex++)  // DWARF :1853
    {
        s32 liNextCornerIndex = (liCornerIndex + 1) % KI_AI_SECTION_EDGES;             // DWARF :1857
        Vector2 lCornerPos(lpAISection->GetCornerX(liCornerIndex), lpAISection->GetCornerZ(liCornerIndex));               // DWARF :1858
        Vector2 lNextCornerPos(lpAISection->GetCornerX(liNextCornerIndex), lpAISection->GetCornerZ(liNextCornerIndex));   // DWARF :1859
        Vector2 lCornerDirection = rw::math::vpu::Normalize(lCornerPos - lNextCornerPos);   // DWARF :1860
        Vector2 lEdgeCenter = 0.5f * (lCornerPos + lNextCornerPos);                    // DWARF :1861
        f32 lfAngleToRoute = rw::math::vpu::Dot(lCornerDirection, lRouteDirection2D);  // DWARF :1862
        bool lbArrowLeft = lfAngleToRoute < 0.0f;                                      // DWARF :1863

        if (rw::math::vpu::Magnitude(lEdgeCenter - lPortalCenter2D) < 1.0f)            // PS3 :1865
        {
            f32 lfY = lpAISection->GetPortal(static_cast<u8>(liPortalIndex))->GetPosition().GetY();   // DWARF :1867
            Vector3 lPoint0(lCornerPos.GetX(), lfY - 40.0f /* 0x82004D0C */, lCornerPos.GetY());           // DWARF :1869
            Vector3 lPoint1(lCornerPos.GetX(), lfY, lCornerPos.GetY());                // DWARF :1870
            Vector3 lPoint2(lNextCornerPos.GetX(), lfY, lNextCornerPos.GetY());        // DWARF :1871
            Vector3 lPoint3(lNextCornerPos.GetX(), lfY - 40.0f, lNextCornerPos.GetY());   // DWARF :1872

            if (rw::math::vpu::Abs(lfAngleToRoute) < 0.1f /* 0x820C424C */)            // :1875
            {
                lpDisplay->DrawSolidQuad(lPoint0, lPoint1, lPoint2, lPoint3, rw::RGBA(255, 64, 64, static_cast<u8>(liAlpha)));   // :1877
            }
            else
            {
                lpDisplay->DrawSolidQuad(lPoint0, lPoint1, lPoint2, lPoint3, rw::RGBA(0, 255, 0, static_cast<u8>(liAlpha)));   // :1881

                if (lbArrowLeft)                                                       // :1883
                {
                    lpDisplay->DrawSolidTriangle(Vector3(lCornerPos.GetX(), lfY - 12.0f /* 0x82013FB0 */, lCornerPos.GetY()),
                                                 Vector3(lCornerPos.GetX(), lfY - 2.0f /* 0x820C41F4 */, lCornerPos.GetY()),
                                                 Vector3(lNextCornerPos.GetX(), lfY - 6.0f /* 0x820C4250 */, lNextCornerPos.GetY()),
                                                 rw::RGBA(255, 0, 0, static_cast<u8>(liAlpha)));
                }
                else
                {
                    lpDisplay->DrawSolidTriangle(Vector3(lCornerPos.GetX(), lfY - 6.0f, lCornerPos.GetY()),   // :1896
                                                 Vector3(lNextCornerPos.GetX(), lfY - 2.0f, lNextCornerPos.GetY()),
                                                 Vector3(lNextCornerPos.GetX(), lfY - 12.0f, lNextCornerPos.GetY()),
                                                 rw::RGBA(255, 0, 0, static_cast<u8>(liAlpha)));
                }
            }
        }
    }
}

// The drift state of the current AI car while it is in range.
void AIDebugComponent::DrawDriftingDebug(CgsDev::Debug2DImmediateRender* lpDisplay)
{
    const AICar* lpAICar = &mpAIModule->maAICars[miCurrentAICar];   // DWARF :1915
    if (lpAICar->meCarState == E_AI_CAR_STATE_IN_RANGE)
    {
        lpDisplay->DrawText(KAAC_DRIFT_BEHAVIOUR[lpAICar->GetDriver()->GetDriftState()], K_DRIFT_TEXT_POSITION,
                            KF_DRIFT_TEXT_SIZE, rw::RGBA(255, 255, 255, 255), false);
    }
}

// ARTIST 0x82767428.
void AIDebugComponent::DeactiveateDriversCallback(void* lpData)
{
    s32 liDriverIndex;                                                                 // DWARF :1936
    AIModule* lpAIModule = static_cast<AIModule*>(lpData);                             // DWARF :1938

    for (liDriverIndex = 0; liDriverIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; liDriverIndex++)   // PS3 :1940
    {
        lpAIModule->maAIDrivers[liDriverIndex].mbIsActive = !lpAIModule->maAIDrivers[liDriverIndex].mbIsActive;   // :1942
    }
}

}

#undef CGS_ARTIST_FILE
