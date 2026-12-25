// BrnWorld::RaceCarEntityModuleDebugComponent -- the race-car entity module's debug page.
// See the header banner for the layout and the declaration gate.
//
// Every body below is the console's own, read from its asm:
//   Construct, GetName, AirRamAddNew, ResetAverageSpeedCallback, OnActivate, Update,
//   RenderWorld, RenderTailgateCones, RenderSingleDebugCone, DrawResetOnWaterHeight,
//   RenderHUD, RenderEngineState, RenderTrafficRelated, DrawTextWithOffsets.
//
// The 3D renderer's rw::RGBA(r,g,b,a) packs (a<<24)|(b<<16)|(g<<8)|r;
// the 2D renderer takes the original packed word (CgsDev::RGBA).
//
// The console's "draw text at x, y" helper used by these HUDs is the scalar
// Debug2DImmediateRender::DrawText(text, x, y, scale, colour) overload (it builds the Vector2 and
// forwards with screen culling disabled), so the bodies call that overload directly.

#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModuleDebugComponent.h"

#include "GameShared/GameClasses/Core/CgsCoreConstants.h"   // CgsCore::KF_MPS_TO_MPH
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule.h"   // module, ActiveRaceCar, RaceCarStreamer
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnActiveRaceCar.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCar.h"               // RaceCar::GetPersistentDamage
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarStreamer.h"
#include "GameSource/BurnoutConstants.h"                                                  // EActiveRaceCarIndex + range-guarded operator++
#include "SharedClasses/World/BrnCollisionTag.h"                                          // CollisionTag::GetTrafficInfo
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                                        // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsID.h"                                            // CgsIDUnCompress
#include "GameShared/GameClasses/Development/CgsStrStream.h"                              // StrStream / SimpleStrStream
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"            // DebugUI::GetVariableManager
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Variables/CgsVariableManager.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"
#include "rw/math/vpu/vector3_operation.h"                                                // Magnitude, operator+/-/*
#include "SDKs/XboxMath/XMVectorSin.h"
#include "SDKs/XboxMath/XMVectorCos.h"
#include "SDKs/XboxMath/XMVectorTan.h"

#include <cmath>                                                                          // atan2, sinf, cosf, tanf
#include <cstdlib>
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModuleDebugComponent.cpp"

// "Graphics/Vehicles.../Wheels to Render" -- the shared wheel-count switch RenderRaceCar and
// TrafficEntityModule::RenderTrafficCar read (defined beside RenderRaceCar). The console keeps it
// as a u32 and registers it through the u32 variable path.
extern s32 giWheelsToRender;

namespace BrnWorld
{
    // The vehicle LOD policy tables and switches ("Graphics/Vehicles.../LODs..."), defined beside
    // WorldModule::CalculateVehicleLODs, their reader.
    extern f32  KA_VEHICLE_QUALITY_LOD_DISTANCE[5];
    extern f32  KA_VEHICLE_AGGRESSIVE_LOD_DISTANCE[5];
    extern bool sbUseDynamicLods;
    extern bool sbUseFixedLods;
    extern bool sbUseAggressiveLods;
    extern s32  siFixedVehicleLod;
    extern const f32 KF_TWO_PI;   // BrnRaceCarEntityModule.cpp, DWARF :213; RenderTrafficRelated loads the word (0x822D5818)

    // DWARF :41, 0x82014A58.
    const f32 KF_DEBUG_TEXT_SIZE = 12.0f;

namespace
{
    namespace vpu = rw::math::vpu;

    // KRGBA_TEXT_WHITE retired (no DWARF name): its 5 use(s) spell rw::RGBA(255, 255, 255, 255), the immediate the u32 constant gave

}

// ================================================================================================
// Lifecycle
// ================================================================================================

// The base Construct, the module pointer (asserted), then the members the console zeroes. The
// average-speed toggle, mbDrawDamageHUD, mbRenderCurrentDistrict, mbAirRam, mMag and the
// intersection array are left as they are, exactly as the console leaves them.
void RaceCarEntityModuleDebugComponent::Construct(RaceCarEntityModule* lpRaceCarEntityModule)
{
    CgsDev::DebugComponent::Construct();   // ARTIST 0x822A7874 (folded at 0x8284CB38)
    CGS_ASSERT_AT(lpRaceCarEntityModule != 0, "lpRaceCarEntityModule != NULL",
                  "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModuleDebugComponent.cpp",
                  64);   // ARTIST file string 0x820171B8

    mpRaceCarEntityModule = lpRaceCarEntityModule;

    // ARTIST's store order (0x822A7914..0x822A797C; the identity rows are built on the stack and
    // copied in between):
    mbRenderTailgateCones    = false;     // +0x140
    mfAverageSpeed           = 0.0f;      // +0x148
    mbShowEngineState        = false;     // +0x142
    mbRenderCarDamageState   = false;     // +0x10
    mbRenderCarSreamingState = false;     // +0x11
    miLastDriftDistance      = 0;         // +0x18
    miLastInAirDistance      = 0;         // +0x1C
    miLastOncomingDistance   = 0;         // +0x20
    miAverageSpeedFrameCount = 0;         // +0x14C
    mbTrafficRelatedData     = false;     // +0x150
    mbRenderLastResetInfo    = false;     // +0x12
    mbRenderPlayerResetPositions = false; // +0x13

    // Identity rotation, zero translation, zero w lanes -- the four rows the console builds on
    // the stack and copies in.
    mLastResetTransform.SetIdentity();

    mbDrawResetOnWaterHeight = false;     // +0x143
    mbForceOnlineFreeburnSpawnPosition = false;   // +0x16
}

// ARTIST RaceCarEntityModule::Destruct 822F3E1C..822F3E54 inlines this teardown.
void RaceCarEntityModuleDebugComponent::Destruct()
{
    CGS_ASSERT_AT(mpRaceCarEntityModule != 0, "mpRaceCarEntityModule != NULL", CGS_ARTIST_FILE, 103);   // ARTIST 0x822F3E30 li r5,0x67, file 0x820171B8
    mpRaceCarEntityModule = 0;
    DebugComponent::Destruct();
}

const char* RaceCarEntityModuleDebugComponent::GetName() const
{
    return "Race Car Entity";
}

// "Apply Ram" menu action.
void RaceCarEntityModuleDebugComponent::AirRamAddNew(void* lpData)
{
    RaceCarEntityModuleDebugComponent* lpComponent =
        static_cast<RaceCarEntityModuleDebugComponent*>(lpData);
    lpComponent->mbAirRam = true; // ARTIST 822A79A8: the callback's sole side effect.
}

// "Reset average speed" menu action.
void RaceCarEntityModuleDebugComponent::ResetAverageSpeedCallback(void* lpData)
{
    RaceCarEntityModuleDebugComponent* lpComponent = static_cast<RaceCarEntityModuleDebugComponent*>(lpData);
    lpComponent->mfAverageSpeed           = 0.0f;
    lpComponent->miAverageSpeedFrameCount = 0;
}

// ================================================================================================
// Debug menu
// ================================================================================================

void RaceCarEntityModuleDebugComponent::OnActivate()
{
    RegisterVariable(&mbRenderCarDamageState,       "Render car damage state");
    RegisterVariable(&mbRenderCarSreamingState,     "Render car streaming state");
    RegisterVariable(&mbRenderLastResetInfo,        "Show place on track info");
    RegisterVariable(&mbRenderPlayerResetPositions, "Show player reset positions");
    RegisterVariable(&mbShowAverageSpeed,           "Show average speed");
    RegisterFunction(ResetAverageSpeedCallback, this, "Reset average speed");
    RegisterVariable(&mpRaceCarEntityModule->mbSixaxisSteeringEnabled, "SIXAXIS steering");
    RegisterVariable(&mbShowEngineState,            "Show player engine state");
    RegisterVariable(&mbTrafficRelatedData,         "Traffic Related");
    // ARTIST registers both dormant controls. The callback only latches mbAirRam;
    // no original consumer reads that flag or mMag to create a physics event.
    RegisterFunction(AirRamAddNew, this, "Apply Ram");
    RegisterVariable(&mMag, "Magnitude");
    SetRange(&mMag, 0.0f, 100.0f);

    RegisterVariable(&mpRaceCarEntityModule->mbDisplayPlayerCarPosition, "Show Player Car Position");
    RegisterVariable(&mbRenderCurrentDistrict,              "Render current district");

    // ---- tailgating ----
    RegisterVariable(&mpRaceCarEntityModule->mfCurrentTailgateDuration, "Tailgate...", "Duration");
    RegisterVariable(&mbRenderTailgateCones,               "Tailgate...", "Render Cones");
    RegisterVariable(&KF_TAILGATING_CONE_HALF_ANGLE_RADS,  "Tailgate...", "Cone HalfAngle (Rads)");
    SetStep(&KF_TAILGATING_CONE_HALF_ANGLE_RADS, 0.0314159282f);
    RegisterVariable(&KF_TAILGATING_CONE_DEPTH,            "Tailgate...", "Cone Depth");
    SetStep(&KF_TAILGATING_CONE_DEPTH, 2.0f);
    RegisterVariable(&KF_MIN_TAILGATE_DURATION,            "Tailgate...", "Min Duration");
    SetStep(&KF_MIN_TAILGATE_DURATION, 0.1f);
    RegisterVariable(&KF_TAILGATING_MAX_RELATIVE_VELOCITY_MAGNITUDE, "Tailgate...", "Max Relative Speed");
    RegisterVariable(&KF_MIN_TAILGATEE_SPEED,              "Tailgate...", "Min Tailgate Speed");

    // ---- race-car rendering ----
    RegisterVariable(&mpRaceCarEntityModule->mbRenderCarsDuringCrash, "Physics.../Deformation...", "Render Race Cars");
    RegisterVariable(&mpRaceCarEntityModule->mbRenderWheels,          "Physics.../Deformation...", "Render Wheels   ");

    // ---- colour overrides ----
    RegisterVariable(&mpRaceCarEntityModule->DEBUG_mbOverrideCarColor,    "Graphics/Vehicles.../Colour...", "Override Colour");
    RegisterVariable(&mpRaceCarEntityModule->DEBUG_mfOverridePaintColorR, "Graphics/Vehicles.../Colour...", "Paint R");
    RegisterVariable(&mpRaceCarEntityModule->DEBUG_mfOverridePaintColorG, "Graphics/Vehicles.../Colour...", "Paint G");
    RegisterVariable(&mpRaceCarEntityModule->DEBUG_mfOverridePaintColorB, "Graphics/Vehicles.../Colour...", "Paint B");
    RegisterVariable(&mpRaceCarEntityModule->DEBUG_mfOverridePearlColorR, "Graphics/Vehicles.../Colour...", "Pearl R");
    RegisterVariable(&mpRaceCarEntityModule->DEBUG_mfOverridePearlColorG, "Graphics/Vehicles.../Colour...", "Pearl G");
    RegisterVariable(&mpRaceCarEntityModule->DEBUG_mfOverridePearlColorB, "Graphics/Vehicles.../Colour...", "Pearl B");
    RegisterVariable(&mpRaceCarEntityModule->DEBUG_mbOverrideCarPalette,  "Graphics/Vehicles.../Colour...", "Override Palette");
    RegisterVariable(&mpRaceCarEntityModule->DEBUG_miPaletteIndex,        "Graphics/Vehicles.../Colour...", "Palette Index");
    RegisterVariable(&mpRaceCarEntityModule->DEBUG_miColourIndex,         "Graphics/Vehicles.../Colour...", "Colour Index");
    SetRange(&mpRaceCarEntityModule->DEBUG_mfOverridePaintColorR, 0.0f, 1.0f);
    SetRange(&mpRaceCarEntityModule->DEBUG_mfOverridePaintColorG, 0.0f, 1.0f);
    SetRange(&mpRaceCarEntityModule->DEBUG_mfOverridePaintColorB, 0.0f, 1.0f);
    SetRange(&mpRaceCarEntityModule->DEBUG_mfOverridePearlColorR, 0.0f, 1.0f);
    SetRange(&mpRaceCarEntityModule->DEBUG_mfOverridePearlColorG, 0.0f, 1.0f);
    SetRange(&mpRaceCarEntityModule->DEBUG_mfOverridePearlColorB, 0.0f, 1.0f);
    SetStep(&mpRaceCarEntityModule->DEBUG_mfOverridePaintColorR, 0.05f);
    SetStep(&mpRaceCarEntityModule->DEBUG_mfOverridePaintColorG, 0.05f);
    SetStep(&mpRaceCarEntityModule->DEBUG_mfOverridePaintColorB, 0.05f);
    SetStep(&mpRaceCarEntityModule->DEBUG_mfOverridePearlColorR, 0.05f);
    SetStep(&mpRaceCarEntityModule->DEBUG_mfOverridePearlColorG, 0.05f);
    SetStep(&mpRaceCarEntityModule->DEBUG_mfOverridePearlColorB, 0.05f);
    SetRange(&mpRaceCarEntityModule->DEBUG_miPaletteIndex, 0, 3);
    SetRange(&mpRaceCarEntityModule->DEBUG_miColourIndex,  0, 50);

    // ---- damage overrides ----
    RegisterVariable(&mpRaceCarEntityModule->DEBUG_mbOverrideDamage,       "Graphics/Vehicles.../Damage...", "Override Damage");
    RegisterVariable(&mpRaceCarEntityModule->DEBUG_mfVehicleScratchAmount, "Graphics/Vehicles.../Damage...", "Scratch Amount");
    RegisterVariable(&mpRaceCarEntityModule->DEBUG_mfVehicleDustAmount,    "Graphics/Vehicles.../Damage...", "Dust Amount");
    RegisterVariable(&mpRaceCarEntityModule->DEBUG_mfVehicleCrumpleAmount, "Graphics/Vehicles.../Damage...", "Crumple Amount");
    SetRange(&mpRaceCarEntityModule->DEBUG_mfVehicleScratchAmount, 0.0f, 1.0f);
    SetRange(&mpRaceCarEntityModule->DEBUG_mfVehicleDustAmount,    0.0f, 1.0f);
    SetRange(&mpRaceCarEntityModule->DEBUG_mfVehicleCrumpleAmount, 0.0f, 1.0f);
    SetStep(&mpRaceCarEntityModule->DEBUG_mfVehicleScratchAmount, 0.05f);
    SetStep(&mpRaceCarEntityModule->DEBUG_mfVehicleDustAmount,    0.05f);
    SetStep(&mpRaceCarEntityModule->DEBUG_mfVehicleCrumpleAmount, 0.05f);

    // ---- self-illumination overrides ----
    RegisterVariable(&mpRaceCarEntityModule->DEBUG_mfSelfIlluminationR, "Graphics/Vehicles.../Illumination...", "Brake / High Beam");
    RegisterVariable(&mpRaceCarEntityModule->DEBUG_mfSelfIlluminationG, "Graphics/Vehicles.../Illumination...", "Driving");
    RegisterVariable(&mpRaceCarEntityModule->DEBUG_mfSelfIlluminationB, "Graphics/Vehicles.../Illumination...", "Reversing");
    SetRange(&mpRaceCarEntityModule->DEBUG_mfSelfIlluminationR, 0.0f, 1.0f);
    SetRange(&mpRaceCarEntityModule->DEBUG_mfSelfIlluminationG, 0.0f, 1.0f);
    SetRange(&mpRaceCarEntityModule->DEBUG_mfSelfIlluminationB, 0.0f, 1.0f);
    SetStep(&mpRaceCarEntityModule->DEBUG_mfSelfIlluminationR, 0.1f);
    SetStep(&mpRaceCarEntityModule->DEBUG_mfSelfIlluminationG, 0.1f);
    SetStep(&mpRaceCarEntityModule->DEBUG_mfSelfIlluminationB, 0.1f);

    // ---- wheel count: registered under its absolute path, straight into the variable manager ----
    u32* lpuWheelsToRender = reinterpret_cast<u32*>(&giWheelsToRender);   // a u32 on the console
    GetUI().GetVariableManager().RegisterVariable(lpuWheelsToRender, "Graphics/Vehicles...", "Wheels to Render");
    SetRange(lpuWheelsToRender, 0u, 4);

    // ---- vehicle LODs ----
    RegisterVariable(&sbUseDynamicLods,    "Graphics/Vehicles.../LODs...", "Use Dynamic LODs");
    RegisterVariable(&sbUseFixedLods,      "Graphics/Vehicles.../LODs...", "Use Fixed LODs");
    RegisterVariable(&sbUseAggressiveLods, "Graphics/Vehicles.../LODs...", "Use Aggressive LODs");
    RegisterVariable(&siFixedVehicleLod,   "Graphics/Vehicles.../LODs...", "Vehicle LOD");
    RegisterVariable(&KA_VEHICLE_QUALITY_LOD_DISTANCE[0],    "Graphics/Vehicles.../LODs...", "Quality LOD 0");
    RegisterVariable(&KA_VEHICLE_QUALITY_LOD_DISTANCE[1],    "Graphics/Vehicles.../LODs...", "Quality LOD 1");
    RegisterVariable(&KA_VEHICLE_QUALITY_LOD_DISTANCE[2],    "Graphics/Vehicles.../LODs...", "Quality LOD 2");
    RegisterVariable(&KA_VEHICLE_QUALITY_LOD_DISTANCE[3],    "Graphics/Vehicles.../LODs...", "Quality LOD 3");
    RegisterVariable(&KA_VEHICLE_QUALITY_LOD_DISTANCE[4],    "Graphics/Vehicles.../LODs...", "Quality LOD 4");
    RegisterVariable(&KA_VEHICLE_AGGRESSIVE_LOD_DISTANCE[0], "Graphics/Vehicles.../LODs...", "Aggressive LOD 0");
    RegisterVariable(&KA_VEHICLE_AGGRESSIVE_LOD_DISTANCE[1], "Graphics/Vehicles.../LODs...", "Aggressive LOD 1");
    RegisterVariable(&KA_VEHICLE_AGGRESSIVE_LOD_DISTANCE[2], "Graphics/Vehicles.../LODs...", "Aggressive LOD 2");
    RegisterVariable(&KA_VEHICLE_AGGRESSIVE_LOD_DISTANCE[3], "Graphics/Vehicles.../LODs...", "Aggressive LOD 3");
    RegisterVariable(&KA_VEHICLE_AGGRESSIVE_LOD_DISTANCE[4], "Graphics/Vehicles.../LODs...", "Aggressive LOD 4");
    SetRange(&siFixedVehicleLod, 0, 4);
    SetRange(&KA_VEHICLE_QUALITY_LOD_DISTANCE[0], 0.0f, 300.0f);
    SetRange(&KA_VEHICLE_QUALITY_LOD_DISTANCE[1], 0.0f, 300.0f);
    SetRange(&KA_VEHICLE_QUALITY_LOD_DISTANCE[2], 0.0f, 300.0f);
    SetRange(&KA_VEHICLE_QUALITY_LOD_DISTANCE[3], 0.0f, 300.0f);
    SetRange(&KA_VEHICLE_QUALITY_LOD_DISTANCE[4], 0.0f, 300.0f);
    SetStep(&KA_VEHICLE_QUALITY_LOD_DISTANCE[0], 1.0f);
    SetStep(&KA_VEHICLE_QUALITY_LOD_DISTANCE[1], 1.0f);
    SetStep(&KA_VEHICLE_QUALITY_LOD_DISTANCE[2], 1.0f);
    SetStep(&KA_VEHICLE_QUALITY_LOD_DISTANCE[3], 1.0f);
    SetStep(&KA_VEHICLE_QUALITY_LOD_DISTANCE[4], 1.0f);
    SetRange(&KA_VEHICLE_AGGRESSIVE_LOD_DISTANCE[0], 0.0f, 300.0f);
    SetRange(&KA_VEHICLE_AGGRESSIVE_LOD_DISTANCE[1], 0.0f, 300.0f);
    SetRange(&KA_VEHICLE_AGGRESSIVE_LOD_DISTANCE[2], 0.0f, 300.0f);
    SetRange(&KA_VEHICLE_AGGRESSIVE_LOD_DISTANCE[3], 0.0f, 300.0f);
    SetRange(&KA_VEHICLE_AGGRESSIVE_LOD_DISTANCE[4], 0.0f, 300.0f);
    SetStep(&KA_VEHICLE_AGGRESSIVE_LOD_DISTANCE[0], 1.0f);
    SetStep(&KA_VEHICLE_AGGRESSIVE_LOD_DISTANCE[1], 1.0f);
    SetStep(&KA_VEHICLE_AGGRESSIVE_LOD_DISTANCE[2], 1.0f);
    SetStep(&KA_VEHICLE_AGGRESSIVE_LOD_DISTANCE[3], 1.0f);
    SetStep(&KA_VEHICLE_AGGRESSIVE_LOD_DISTANCE[4], 1.0f);

    // ---- reset on water ----
    RegisterVariable(&mbDrawResetOnWaterHeight, "Draw reset on water height");
    RegisterVariable(&mpRaceCarEntityModule->mfResetOnWaterHeight, "Reset on water height");
    SetRange(&mpRaceCarEntityModule->mfResetOnWaterHeight, 0.0f, 0.5f);
    SetStep(&mpRaceCarEntityModule->mfResetOnWaterHeight, 0.01f);

    RegisterVariable(&mbForceOnlineFreeburnSpawnPosition, "Force Online Freeburn Spawn Position");
}

// ================================================================================================
// Per-frame
// ================================================================================================

// The player's running mean speed (m/s): new mean = (speed + mean * n) / (n + 1).
void RaceCarEntityModuleDebugComponent::Update()
{
    ActiveRaceCar* lpPlayerCar =
        mpRaceCarEntityModule->GetActiveRaceCar(mpRaceCarEntityModule->GetPlayerActiveRaceCarIndex());

    if (lpPlayerCar != 0)
    {
        const f32 lfSpeed = rw::math::vpu::Magnitude(lpPlayerCar->GetVelocity()).GetFloat();
        const s32 liFrameCount = miAverageSpeedFrameCount;
        miAverageSpeedFrameCount = liFrameCount + 1;

        mfAverageSpeed = (static_cast<f32>(liFrameCount) * mfAverageSpeed + lfSpeed)
                       / static_cast<f32>(liFrameCount + 1);
    }
}

// ================================================================================================
// World overlays
// ================================================================================================

void RaceCarEntityModuleDebugComponent::RenderWorld(CgsDev::Debug3DImmediateRender* lpRender)
{
    const rw::RGBA lWhite(0xFF, 0xFF, 0xFF, 0xFF);

    if (mbRenderTailgateCones)
    {
        RenderTailgateCones(lpRender);
    }

    // The last place-on-track: its transform, its line test and every intersection it found.
    if (mbRenderLastResetInfo)
    {
        lpRender->DrawAxis(mLastResetTransform);
        lpRender->DrawLine(mLastResetLineTestStart, mLastResetLineTestEnd, lWhite);

        for (u32 luIntersection = 0; luIntersection < mLastResetLineTestIntersections.GetLength(); ++luIntersection)
        {
            lpRender->DrawSphere(mLastResetLineTestIntersections.GetItem(luIntersection), 2.0f, lWhite);
        }
    }

    // The player's reset ring: one sphere at the position row of every recorded transform.
    if (mbRenderPlayerResetPositions)
    {
        ActiveRaceCar* lpPlayerCar =
            mpRaceCarEntityModule->GetActiveRaceCar(mpRaceCarEntityModule->GetPlayerActiveRaceCarIndex());

        for (s32 liTransform = 0; liTransform < lpPlayerCar->mPrevTransforms.GetLength(); ++liTransform)
        {
            lpRender->DrawSphere(lpPlayerCar->mPrevTransforms[static_cast<u32>(liTransform)].wAxis,
                                 2.0f, lWhite);
        }
    }

    if (mbDrawResetOnWaterHeight)
    {
        DrawResetOnWaterHeight(lpRender);
    }
}

// One translucent cone per other active car, apex KF_Z_OFFSET_FROM_CAR_CENTRE_TO_CONE_APEX ahead
// of its centre along its direction and opening KF_TAILGATING_CONE_DEPTH back along its z axis.
void RaceCarEntityModuleDebugComponent::RenderTailgateCones(CgsDev::Debug3DImmediateRender* lpDisplay)
{
    EActiveRaceCarIndex  lePlayerActiveRaceCarIndex = mpRaceCarEntityModule->GetPlayerActiveRaceCarIndex();
    const ActiveRaceCar* lpActiveRaceCars           = mpRaceCarEntityModule->maActiveRaceCars;
    EActiveRaceCarIndex  leActiveRaceCarIndex;

    // The console reads both and uses neither (0x822D5488 .. 0x822D54B8).
    Vector3 lPlayerPos_WorldSpace = lpActiveRaceCars[lePlayerActiveRaceCarIndex].GetPosition();
    Vector3 lPlayerVel_WorldSpace = lpActiveRaceCars[lePlayerActiveRaceCarIndex].GetPhysicsState()->mLinearVelocity;

    for (leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
    {
        const ActiveRaceCar* lpActiveRaceCar = &lpActiveRaceCars[leActiveRaceCarIndex];

        if (leActiveRaceCarIndex != lePlayerActiveRaceCarIndex && lpActiveRaceCar->IsActive())
        {
            // The cone opens backwards from a point ahead of the car.
            Matrix44Affine lCone = lpActiveRaceCar->GetTransform();
            lCone.Pos() += KF_Z_OFFSET_FROM_CAR_CENTRE_TO_CONE_APEX * lpActiveRaceCar->GetDirection();
            lCone.At()   = lCone.At() * -KF_TAILGATING_CONE_DEPTH;

            RenderSingleDebugCone(lpDisplay, lCone, KF_TAILGATING_CONE_HALF_ANGLE_RADS, rw::RGBA(0x00, 0xB4, 0x32, 0x50), 32);
        }
    }
}

// A solid cone with its apex at the transform's position row and its base circle at the end of
// the z axis, radius |z| * tan(half angle), built from liNumSegments double-sided triangles (each
// drawn as a degenerate quad in both windings).
void RaceCarEntityModuleDebugComponent::RenderSingleDebugCone(CgsDev::Debug3DImmediateRender* lpDisplay,
                                                              Matrix44Affine::InParam lCone, const VecFloat lfHalfAngle,
                                                              rw::RGBA lColour, s32 liNumSegments) const
{
    const VecFloat lfBaseRadius   = rw::math::vpu::Magnitude(lCone.At()) * rw::math::vpu::Tan(lfHalfAngle);
    const VecFloat lfSegmentAngle = rw::math::fpu::TWO_PI / liNumSegments;

    for (s32 i = 0; i < liNumSegments; i++)
    {
        VecFloat lCurrentAngle = lfSegmentAngle * VecFloat(static_cast<f32>(i));
        VecFloat lNextAngle    = lCurrentAngle + lfSegmentAngle;

        VecFloat lSinAngle  = rw::math::vpu::Sin(lCurrentAngle);
        VecFloat lCosAngle  = rw::math::vpu::Cos(lCurrentAngle);
        VecFloat lSinAngle2 = rw::math::vpu::Sin(lNextAngle);
        VecFloat lCosAngle2 = rw::math::vpu::Cos(lNextAngle);

        Vector3 lSpherePointOffsetA = lCone.At() + (lCone.Right() * lCosAngle + lCone.Up() * lSinAngle) * lfBaseRadius;
        Vector3 lSpherePointOffsetB = lCone.At() + (lCone.Right() * lCosAngle2 + lCone.Up() * lSinAngle2) * lfBaseRadius;

        // Both windings, so the cone shows from inside and outside.
        lpDisplay->DrawSolidQuad(lCone.Pos(), lCone.Pos(), lCone.Pos() + lSpherePointOffsetA, lCone.Pos() + lSpherePointOffsetB, lColour);
        lpDisplay->DrawSolidQuad(lCone.Pos(), lCone.Pos(), lCone.Pos() + lSpherePointOffsetB, lCone.Pos() + lSpherePointOffsetA, lColour);
    }
}

// An arrow from the player's lowest point down by the module's reset-on-water height, and a
// small sphere at the lowest point.
void RaceCarEntityModuleDebugComponent::DrawResetOnWaterHeight(CgsDev::Debug3DImmediateRender* lpDisplay)
{
    const ActiveRaceCar* lpPlayerActiveRaceCar = mpRaceCarEntityModule->GetPlayerActiveRaceCar();
    Vector3 lLineStart = lpPlayerActiveRaceCar->GetPosition();
    Vector3 lLineEnd = lLineStart;
    lLineStart.GetY() = lpPlayerActiveRaceCar->mvfLowestPointWorldSpace;
    lLineEnd.GetY() = lLineStart.GetY() - mpRaceCarEntityModule->mfResetOnWaterHeight;

    lpDisplay->DrawArrow(lLineStart, lLineEnd, rw::RGBA(255, 255, 255, 255));
    lpDisplay->DrawSphere(lLineStart, 0.1f, rw::RGBA(255, 255, 255, 255));
}

// ================================================================================================
// HUD
// ================================================================================================

void RaceCarEntityModuleDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpRender)
{
    // One line per active-race-car slot: "<slot>:" then, for an active car,
    // "Damaged: <bool>, <persistent damage>".
    if (mbRenderCarDamageState)
    {
        for (EActiveRaceCarIndex leIndex = E_ACTIVE_RACE_CAR_INDEX_0; leIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leIndex++)
        {
            CgsDev::SimpleStrStream lLine;
            ActiveRaceCar* lpCar = mpRaceCarEntityModule->GetActiveRaceCar(leIndex);

            lLine << static_cast<s32>(leIndex) << ":";

            if (lpCar->IsActive())
            {
                const bool lbDamaged = lpCar->GetRenderParams()->IsDamaged();
                lLine << "Damaged: " << (lbDamaged ? "true" : "false") << ", ";
                lLine << lpCar->GetGlobalRaceCar()->GetPersistentDamage();
            }

            lpRender->DrawText(lLine.GetBuffer(), 100.0f,
                               static_cast<f32>(leIndex) * 20.0f + 100.0f,
                               16.0f, rw::RGBA(255, 255, 255, 255));
        }
    }

    // One line per streamer slot: the loaded model, its Unused / Loaded state and the desired
    // model with its priority, or "Inactive".
    if (mbRenderCarSreamingState)
    {
        RaceCarStreamer& lrStreamer = mpRaceCarEntityModule->mRaceCarStreamer;

        for (s32 liActiveRaceCar = 0; liActiveRaceCar < RaceCarStreamer::KI_MAX_ACTIVE_RACE_CARS; ++liActiveRaceCar)
        {
            char lacLine[256];
            CgsDev::StrStream lLine(lacLine, 256);

            lLine << liActiveRaceCar << ": ";

            if (lrStreamer.IsRaceCarActive(liActiveRaceCar))
            {
                char lacId[KI_CGSID_STRING_LEN];
                CgsIDUnCompress(lrStreamer.GetCarModelId(liActiveRaceCar), lacId);
                lLine << lacId;

                if (lrStreamer.maxLoadFlags[liActiveRaceCar] & RaceCarStreamer::E_LOADFLAG_UNUSED)
                {
                    lLine << ", Unused";
                }

                if (lrStreamer.IsRaceCarLoaded(liActiveRaceCar))
                {
                    lLine << ", Loaded";
                }

                if (lrStreamer.maDesiredCarIds[liActiveRaceCar] != 0)
                {
                    CgsIDUnCompress(lrStreamer.maDesiredCarIds[liActiveRaceCar], lacId);
                    lLine << ", (Desired: " << lacId << ", Priority: ";
                    lLine << lrStreamer.maDesiredPriorities[liActiveRaceCar] << ")";
                }
            }
            else
            {
                lLine << "Inactive";
            }

            lpRender->DrawText(lLine.GetBuffer(), 100.0f,
                               static_cast<f32>(liActiveRaceCar) * 20.0f + 100.0f,
                               16.0f, rw::RGBA(255, 255, 255, 255));
        }
    }

    if (mbShowAverageSpeed)
    {
        char lacLine[256];
        CgsDev::StrStream lLine(lacLine, 256);

        lLine << "Average speed: " << static_cast<s32>(mfAverageSpeed * CgsCore::KF_MPS_TO_MPH)   /* 0x822EDAE4: CgsCore's word 0x830180B0 */ << " mph";

        lpRender->DrawText(lLine.GetBuffer(), 32.0f, 32.0f,
                           20.0f, rw::RGBA(255, 255, 255, 255));
    }

    if (mbShowEngineState)
    {
        RenderEngineState(lpRender);
    }

    if (mbTrafficRelatedData)
    {
        RenderTrafficRelated(lpRender);
    }

}

void RaceCarEntityModuleDebugComponent::RenderEngineState(CgsDev::Debug2DImmediateRender* lpRenderer)
{
    ActiveRaceCar* lpPlayerCar =
        mpRaceCarEntityModule->GetActiveRaceCar(mpRaceCarEntityModule->GetPlayerActiveRaceCarIndex());

    // ARTIST 0x822C30B0-0x822C30D8 guards this colour on first use.
    static const rw::RGBA KU_INFO_TEXT_COLOUR(0x14, 0xB4, 0x14, 0xFF);

    f32 lfTextXPos = 140.0f; // ARTIST 0x82013FBC.
    f32 lfTextYPos = 120.0f; // ARTIST 0x82014948.

    Vector2 lTextPos(lfTextXPos, lfTextYPos);

    switch (lpPlayerCar->GetEngineState())
    {
        case RaceCarEntityModuleIO::E_ACTIVE_RACE_CAR_ENGINE_STATE_OFF:
            lpRenderer->DrawText("ENGINE OFF", lTextPos, 30.0f, KU_INFO_TEXT_COLOUR, false);
            break;

        case RaceCarEntityModuleIO::E_ACTIVE_RACE_CAR_ENGINE_STATE_STARTING:
            lpRenderer->DrawText("ENGINE STARTING", lTextPos, 30.0f, KU_INFO_TEXT_COLOUR, false);
            break;

        case RaceCarEntityModuleIO::E_ACTIVE_RACE_CAR_ENGINE_STATE_RUNNING:
            lpRenderer->DrawText("ENGINE RUNNING", lTextPos, 30.0f, KU_INFO_TEXT_COLOUR, false);
            break;

        case RaceCarEntityModuleIO::E_ACTIVE_RACE_CAR_ENGINE_STATE_STOPPING:
            lpRenderer->DrawText("ENGINE STOPPING", lTextPos, 30.0f, KU_INFO_TEXT_COLOUR, false);
            break;

        default:
            break;
    }
}

// The player's heading (degrees, [0, 360)) and the traffic direction of the surface under the
// car, with its quadrant.
void RaceCarEntityModuleDebugComponent::RenderTrafficRelated(CgsDev::Debug2DImmediateRender* lpRender)
{
    char lacText[5120];
    CgsDev::StrStream lText(lacText, 5120);

    ActiveRaceCar* lpPlayerCar =
        mpRaceCarEntityModule->GetActiveRaceCar(mpRaceCarEntityModule->GetPlayerActiveRaceCarIndex());
    CGS_ASSERT_AT(lpPlayerCar, "lpPlayerCar", CGS_ARTIST_FILE, 694);

    const BrnPhysics::Vehicle::RaceCarState* lpRaceCarState = lpPlayerCar->GetPhysicsState();
    CGS_ASSERT_AT(lpRaceCarState, "lpRaceCarState", CGS_ARTIST_FILE, 697);

    if (!lpRaceCarState->mAboveGroundTestResult.mbValid)
    {
        return;
    }

    // The tag under the car, copied out of the physics state (the state carries it as the packed
    // group/material word; same unpacking as the module's own reader of this field).
    CollisionTag lCollisionTag = lpRaceCarState->mAboveGroundTestResult.mCollisionTag;

    f32 lfPlayerAngle = static_cast<f32>(atan2(
        static_cast<f64>(lpRaceCarState->mTransform.zAxis.GetZ().GetFloat()),
        static_cast<f64>(lpRaceCarState->mTransform.zAxis.GetX().GetFloat())));
    if (lfPlayerAngle < 0.0f)
    {
        lfPlayerAngle = KF_TWO_PI + lfPlayerAngle;
    }

    lText << "Player Direction: " << lfPlayerAngle * rw::math::fpu::RADIANS_TO_DEGREES << "\n";

    f32 lfTrafficAngle;
    const TrafficDirection leTrafficDirection = lCollisionTag.GetTrafficInfo(&lfTrafficAngle);
    const f32 lfTrafficAngleQuadrant = lfTrafficAngle * 1.27323949f;

    if (leTrafficDirection == E_TRAFFIC_DIRECTION_VALID)
    {
        lText << "Traffic Direction: " << lfTrafficAngle * rw::math::fpu::RADIANS_TO_DEGREES
              << " [Quadrant: " << lfTrafficAngleQuadrant << " ]\n";
    }
    else if (leTrafficDirection == E_TRAFFIC_DIRECTION_NO_LANES)
    {
        lText << "Traffic Direction: No Lanes\n";
    }
    else
    {
        lText << "Traffic Direction: Invalid\n";
    }

    DrawTextWithOffsets(lpRender, &lText, 50.0f, 50.0f);
}

// Draw a stream's text one line at a time: a line ends at a newline, or at the first space once it
// is longer than 128 characters, and each line drops KF_DEBUG_TEXT_SIZE.
// The breaking character stays at the end of the line it ends.
void RaceCarEntityModuleDebugComponent::DrawTextWithOffsets(CgsDev::Debug2DImmediateRender* lpDisplay,
                                                            CgsDev::StrStream* lpStream, f32 lfX, f32 lfY)
{
    char              lacBuffer[4096];
    CgsDev::StrStream lStream(lacBuffer, 4096);
    s32               liCharIndex = 0;
    f32               lfYOffset   = lfY;
    s32               liCharCount = 0;

    for (;;)
    {
        char lcChar = lpStream->GetBuffer()[liCharIndex];
        lStream << lcChar;

        if (lcChar == '\0')
        {
            break;
        }

        if (lcChar == '\n' || (liCharCount > 128 && lcChar == ' '))
        {
            lpDisplay->DrawText(lStream.GetBuffer(), lfX, lfYOffset, KF_DEBUG_TEXT_SIZE, rw::RGBA(255, 255, 255, 255));
            lStream.Reset();
            lfYOffset  += KF_DEBUG_TEXT_SIZE;
            liCharCount = 0;
        }

        liCharIndex++;
        liCharCount++;
    }

    lpDisplay->DrawText(lStream.GetBuffer(), lfX, lfYOffset, KF_DEBUG_TEXT_SIZE, rw::RGBA(255, 255, 255, 255));
    lStream.Reset();
}

// DWARF :818. No out-of-line copy: ResetActiveRaceCar inlines it (0x822F48A8..0x822F48E0).
void RaceCarEntityModuleDebugComponent::PushResetTransform(const Matrix44Affine& lTransform)
{
    mLastResetTransform = lTransform;
}

// DWARF :826. ARTIST expands it in PlaceOnTrackManager::PostSceneUpdate (0x822D33E0..0x822D33F8).
void RaceCarEntityModuleDebugComponent::PushLineTest(Vector3 lLineStart, Vector3 lLineEnd)
{
    mLastResetLineTestStart = lLineStart;
    mLastResetLineTestEnd   = lLineEnd;
}

// DWARF :834. ARTIST expands it in PlaceOnTrackManager::PrePhysicsUpdate (0x822F70BC..0x822F7100).
void RaceCarEntityModuleDebugComponent::PushLineTestIntersection(const CgsSceneManager::SceneManagerIO::OutEventLineTestFineResult* lpLineTestResult)
{
    mLastResetLineTestIntersections.Clear();
    for (s32 liIntersection = 0; liIntersection < lpLineTestResult->miNumIntersections; ++liIntersection)
    {
        mLastResetLineTestIntersections.Append(lpLineTestResult->GetIntersections()[liIntersection].mPosition);
    }
}

} // namespace BrnWorld

#undef CGS_ARTIST_FILE
