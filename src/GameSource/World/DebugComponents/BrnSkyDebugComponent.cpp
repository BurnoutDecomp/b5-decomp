// BrnWorld::EnvironmentSettings::DebugComponent, reconstructed from the
// BURNOUT_X360_ARTIST.XEX routines in BrnSkyDebugComponent.cpp.
#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS // ARTIST Dictionary accessor at 0x827C3048 uses the absolute ResourcePtr assertion path.
#include "GameSource/World/DebugComponents/BrnSkyDebugComponent.h"

#include "GameSource/World/EnvironmentManager/BrnEnvironmentManager.h"
#include "GameSource/World/EnvironmentSettings/BrnEnvironmentSettings.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "SharedClasses/World/BrnEnvironmentDictionary.h"
#include "SharedClasses/World/BrnEnvironmentUtil.h"

#include "rw/math/vpu/vector3_operation.h"

#include <xtl.h>
#include <cmath>
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/DebugComponents/BrnSkyDebugComponent.cpp"
#undef CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS
namespace BrnWorld
{
namespace EnvironmentSettings
{
namespace
{
    f32 ClockToSeconds(u32 luHours, u32 luMinutes, u32 luSeconds)
    {
        return (static_cast<f32>(luHours) * 60.0f
              + static_cast<f32>(luMinutes)) * 60.0f   // 0x82004C6C
              + static_cast<f32>(luSeconds);
    }
}

// @0x827C7668. The first call is DebugComponent::Construct; IDA names the
// empty folded body after an unrelated class.
void DebugComponent::Construct(EnvironmentManager* lpEnvironmentManager)
{
    CgsDev::DebugComponent::Construct();
    CGS_ASSERT_AT(lpEnvironmentManager != 0, "lpEnvironmentManager != NULL", CGS_ARTIST_FILE, 53);   // ARTIST li r5,0x35 (0x827C7698)

    mpEnvironmentManager = lpEnvironmentManager;
    HH_MM_SS(muTimeOfDay_HH, muTimeOfDay_MM, muTimeOfDay_SS, 46800.0f);

    mbUpdateValuesFromTool = false;
    mbPrintDebugInfo = false;
    mbSimulateTimeOfDay = true;
    mfTimeOfDayDelta = std::fabs(54.0f);
    mfCloudDelta = std::fabs(15.0f);

    mafJunkyardKeyLightDirection[0] = 0.0f;
    mafJunkyardKeyLightDirection[1] = -0.98799998f;
    mafJunkyardKeyLightDirection[2] = 0.0f;
    mbCalculateJunkyardKeyLightDirectionFromTime = false;
    mbOverrideJunkyardKeyLightDirection = false;
    mbGetJunkyardKeyLightDirection = false;

    muSunElevTodLBoundHH = 0;
    muSunElevTodLBoundMM = 0;
    muSunElevTodLBoundSS = 0;
    muSunElevTodUBoundHH = 0;
    muSunElevTodUBoundMM = 0;
    muSunElevTodUBoundSS = 0;

    ManagerToDebug();
}

void DebugComponent::Destruct()
{
    CgsDev::DebugComponent::Destruct();
}

const char* DebugComponent::GetName() const
{
    return "Environment";
}

// DecFIGS emits the override as a distinct function returning its shared empty
// string. ARTIST folds it away, which is why there is no separate X360 export.
const char* DebugComponent::GetPath() const
{
    return "";
}

// @0x827B2408. Registration order is menu order.
void DebugComponent::OnActivate()
{
    const char* const KPC_ROOT = "";

#define RegisterFloat(value, group, name, minimum, maximum, step) \
    do { RegisterVariable(value, group, name); SetRange(value, minimum, maximum); SetStep(value, step); } while (0)
#define RegisterClock(value, group, name, maximum) \
    do { RegisterVariable(value, group, name); SetRange(value, 0u, maximum); } while (0)

    RegisterVariable(&mbUpdateValuesFromTool, KPC_ROOT, "Update values from Tool");
    RegisterVariable(&mbPrintDebugInfo, KPC_ROOT, "Print debug information");
    RegisterVariable(&mbSimulateTimeOfDay, KPC_ROOT, "Simulate time of day");
    RegisterVariable(&mpEnvironmentManager->mbUseDefaultEffects, KPC_ROOT,
                     "Override effects in time of day");

    RegisterClock(&muTimeOfDay_HH, KPC_ROOT, "Hours", 23);
    RegisterClock(&muTimeOfDay_MM, KPC_ROOT, "Minutes", 59);
    RegisterClock(&muTimeOfDay_SS, KPC_ROOT, "Seconds", 59);
    RegisterFloat(&mfTimeOfDayDelta, KPC_ROOT, "TOD seconds per frame", 0.0f, 2000.0f, 1.0f);
    RegisterFloat(&mfCloudDelta, KPC_ROOT, "Clouds seconds per frame", 0.0f, 2000.0f, 1.0f);

    RegisterFloat(&mfKeyLightColour_r, KPC_ROOT, "KeyLight R", 0.0f, 10.0f, 0.05f);
    RegisterFloat(&mfKeyLightColour_g, KPC_ROOT, "KeyLight G", 0.0f, 10.0f, 0.05f);
    RegisterFloat(&mfKeyLightColour_b, KPC_ROOT, "KeyLight B", 0.0f, 10.0f, 0.05f);
    RegisterFloat(&mfSpecularColour_r, KPC_ROOT, "Specular R", 0.0f, 10.0f, 0.05f);
    RegisterFloat(&mfSpecularColour_g, KPC_ROOT, "Specular G", 0.0f, 10.0f, 0.05f);
    RegisterFloat(&mfSpecularColour_b, KPC_ROOT, "Specular B", 0.0f, 10.0f, 0.05f);

    RegisterFloat(&mfSkyTopColour_r, "Sky colours", "Top Colour R", 0.0f, 10.0f, 0.01f);
    RegisterFloat(&mfSkyTopColour_g, "Sky colours", "Top Colour G", 0.0f, 10.0f, 0.01f);
    RegisterFloat(&mfSkyTopColour_b, "Sky colours", "Top Colour B", 0.0f, 10.0f, 0.01f);
    RegisterFloat(&mfSkyHorColour_r, "Sky colours", "Hor Colour R", 0.0f, 10.0f, 0.01f);
    RegisterFloat(&mfSkyHorColour_g, "Sky colours", "Hor Colour G", 0.0f, 10.0f, 0.01f);
    RegisterFloat(&mfSkyHorColour_b, "Sky colours", "Hor Colour B", 0.0f, 10.0f, 0.01f);
    RegisterFloat(&mfSkyHorPow, "Sky colours", "Sky Shape", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfSkySunColour_r, "Sky colours", "Sun Colour R", 0.0f, 10.0f, 0.01f);
    RegisterFloat(&mfSkySunColour_g, "Sky colours", "Sun Colour G", 0.0f, 10.0f, 0.01f);
    RegisterFloat(&mfSkySunColour_b, "Sky colours", "Sun Colour B", 0.0f, 10.0f, 0.01f);
    RegisterFloat(&mfSkySunPow, "Sky colours", "Sun Shape", 0.0f, 50.0f, 1.0f);
    RegisterFloat(&mfSkyHorBleedPow, "Sky colours", "Hor bleeding width", 0.01f, 50.0f, 1.0f);
    RegisterFloat(&mfSkyHorBleedScl, "Sky colours", "Hor bleeding height", 0.01f, 50.0f, 1.0f);
    RegisterFloat(&mfSkySunBleedPow, "Sky colours", "Sun/Hor bleeding balance", 0.01f, 50.0f, 1.0f);
    RegisterFloat(&mfSkyDrk, "Sky colours", "Darkness", 0.0f, 1.0f, 0.05f);

    RegisterVariable(&mpEnvironmentManager->mbSetScattColsFromSky, KPC_ROOT,
                     "Set scatt colours from sky");
    RegisterFloat(&mfScattTopColour_r, "Scatt colours", "Top Colour R", 0.0f, 10.0f, 0.01f);
    RegisterFloat(&mfScattTopColour_g, "Scatt colours", "Top Colour G", 0.0f, 10.0f, 0.01f);
    RegisterFloat(&mfScattTopColour_b, "Scatt colours", "Top Colour B", 0.0f, 10.0f, 0.01f);
    RegisterFloat(&mfScattHorColour_r, "Scatt colours", "Hor Colour R", 0.0f, 10.0f, 0.01f);
    RegisterFloat(&mfScattHorColour_g, "Scatt colours", "Hor Colour G", 0.0f, 10.0f, 0.01f);
    RegisterFloat(&mfScattHorColour_b, "Scatt colours", "Hor Colour B", 0.0f, 10.0f, 0.01f);
    RegisterFloat(&mfScattHorPow, "Scatt colours", "Sky Shape", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfScattSunColour_r, "Scatt colours", "Sun Colour R", 0.0f, 10.0f, 0.01f);
    RegisterFloat(&mfScattSunColour_g, "Scatt colours", "Sun Colour G", 0.0f, 10.0f, 0.01f);
    RegisterFloat(&mfScattSunColour_b, "Scatt colours", "Sun Colour B", 0.0f, 10.0f, 0.01f);
    RegisterFloat(&mfScattSunPow, "Scatt colours", "Sun Shape", 0.0f, 50.0f, 1.0f);
    RegisterFloat(&mfScattHorBleedPow, "Scatt colours", "Hor Bleeding Width", 0.01f, 50.0f, 1.0f);
    RegisterFloat(&mfScattHorBleedScl, "Scatt colours", "Hor Bleeding Height", 0.01f, 50.0f, 1.0f);
    RegisterFloat(&mfScattSunBleedPow, "Scatt colours", "Sun/Hor Bleeding Balance", 0.01f, 50.0f, 1.0f);
    RegisterFloat(&mfScattDrk, "Scatt colours", "Darkness", 0.0f, 1.0f, 0.05f);
    RegisterFloat(&mafScattDist[0], KPC_ROOT, "Scattering distance 0", 1.0f, 1000000.0f, 10.0f);
    RegisterFloat(&mafScattDist[1], KPC_ROOT, "Scattering distance 1", 1.0f, 1000000.0f, 50.0f);
    RegisterFloat(&mfScattPow, KPC_ROOT, "Scattering power", 0.0f, 100.0f, 0.1f);
    RegisterFloat(&mfScattCap, KPC_ROOT, "Scattering cap", 0.01f, 1.0f, 0.05f);

    RegisterFloat(&mafCloudLayerDensity[0], "Clouds", "Layer 0 density", 0.0f, 1.0f, 0.02f);
    RegisterFloat(&mafCloudLayerDensity[1], "Clouds", "Layer 1 density", 0.0f, 1.0f, 0.02f);
    RegisterFloat(&mafCloudLayerFeathering[0], "Clouds", "Layer 0 feathering", 0.0f, 1.0f, 0.02f);
    RegisterFloat(&mafCloudLayerFeathering[1], "Clouds", "Layer 1 feathering", 0.0f, 1.0f, 0.02f);
    RegisterFloat(&mafCloudLayerOpacity[0], "Clouds", "Layer 0 opacity", 0.0f, 1.0f, 0.02f);
    RegisterFloat(&mafCloudLayerOpacity[1], "Clouds", "Layer 1 opacity", 0.0f, 1.0f, 0.02f);
    RegisterFloat(&mfCloudLayerDarkColourR, "Clouds", "Layer 0 dark R", 0.0f, 1.0f, 0.05f);
    RegisterFloat(&mfCloudLayerDarkColourG, "Clouds", "Layer 0 dark G", 0.0f, 1.0f, 0.05f);
    RegisterFloat(&mfCloudLayerDarkColourB, "Clouds", "Layer 0 dark B", 0.0f, 1.0f, 0.05f);
    RegisterFloat(&mfCloudLayerLiteColourR, "Clouds", "Layer 0 lite R", 0.0f, 1.0f, 0.05f);
    RegisterFloat(&mfCloudLayerLiteColourG, "Clouds", "Layer 0 lite G", 0.0f, 1.0f, 0.05f);
    RegisterFloat(&mfCloudLayerLiteColourB, "Clouds", "Layer 0 lite B", 0.0f, 1.0f, 0.05f);
    RegisterFloat(&mpEnvironmentManager->mfCloudDistanceCurve, "Clouds", "Distance falloff", 1.0f, 10.0f, 0.1f);

    RegisterVariable(&mpEnvironmentManager->mbSetIrradianceFromSky, KPC_ROOT,
                     "Set Irradiance rig from Sky");
    RegisterFloat(&mfAmbientIrradianceScale, "Irradiance rig", "Irradiance scale", 0.0f, 5.0f, 0.01f);
    RegisterFloat(&mfKeyFillColour_r, "Irradiance rig", "Keyfill colour R", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfKeyFillColour_g, "Irradiance rig", "Keyfill colour G", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfKeyFillColour_b, "Irradiance rig", "Keyfill colour B", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfShadowFillColour_r, "Irradiance rig", "Shadowfill colour R", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfShadowFillColour_g, "Irradiance rig", "Shadowfill colour G", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfShadowFillColour_b, "Irradiance rig", "Shadowfill colour B", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfLeftFillColour_r, "Irradiance rig", "Leftfill colour R", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfLeftFillColour_g, "Irradiance rig", "Leftfill colour G", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfLeftFillColour_b, "Irradiance rig", "Leftfill colour B", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfRightFillColour_r, "Irradiance rig", "Rightfill colour R", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfRightFillColour_g, "Irradiance rig", "Rightfill colour G", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfRightFillColour_b, "Irradiance rig", "Rightfill colour B", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfUpFillColour_r, "Irradiance rig", "Upfill colour R", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfUpFillColour_g, "Irradiance rig", "Upfill colour G", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfUpFillColour_b, "Irradiance rig", "Upfill colour B", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfDownFillColour_r, "Irradiance rig", "Downfill colour R", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfDownFillColour_g, "Irradiance rig", "Downfill colour G", 0.0f, 10.0f, 0.1f);
    RegisterFloat(&mfDownFillColour_b, "Irradiance rig", "Downfill colour B", 0.0f, 10.0f, 0.1f);

    RegisterFloat(&mfSunTiltAtHorizon, KPC_ROOT,
                  "Sun path tilt from vertical at horizon (degrees)", 1.0f, 89.0f, 1.0f);
    RegisterFloat(&mfSunTiltAtMidday, KPC_ROOT,
                  "Sun path tilt from vertical at midday (degrees)", 1.0f, 89.0f, 1.0f);

    // ARTIST 0x827B38D8–0x827B39A4 registers all three axes before setting ranges and steps.
    RegisterVariable(&mafJunkyardKeyLightDirection[0], "Junkyard Lighting", "LightX");
    RegisterVariable(&mafJunkyardKeyLightDirection[1], "Junkyard Lighting", "LightY");
    RegisterVariable(&mafJunkyardKeyLightDirection[2], "Junkyard Lighting", "LightZ");
    SetRange(&mafJunkyardKeyLightDirection[0], -1.0f, 1.0f);
    SetRange(&mafJunkyardKeyLightDirection[1], -1.0f, 1.0f);
    SetRange(&mafJunkyardKeyLightDirection[2], -1.0f, 1.0f);
    SetStep(&mafJunkyardKeyLightDirection[0], 0.05f);
    SetStep(&mafJunkyardKeyLightDirection[1], 0.05f);
    SetStep(&mafJunkyardKeyLightDirection[2], 0.05f);
    RegisterVariable(&mbCalculateJunkyardKeyLightDirectionFromTime,
                     "Junkyard Lighting", "Set from time of day");
    RegisterVariable(&mbOverrideJunkyardKeyLightDirection,
                     "Junkyard Lighting", "Override key light direction");
    RegisterVariable(&mbGetJunkyardKeyLightDirection,
                     "Junkyard Lighting", "Get current values");

    RegisterClock(&muSunElevTodLBoundHH, "Sun Clamp", "LBound Hours", 23);
    RegisterClock(&muSunElevTodLBoundMM, "Sun Clamp", "LBound Minutes", 59);
    RegisterClock(&muSunElevTodLBoundSS, "Sun Clamp", "LBound Seconds", 59);
    RegisterClock(&muSunElevTodUBoundHH, "Sun Clamp", "UBound Hours", 23);
    RegisterClock(&muSunElevTodUBoundMM, "Sun Clamp", "UBound Minutes", 59);
    RegisterClock(&muSunElevTodUBoundSS, "Sun Clamp", "UBound Seconds", 59);
#undef RegisterFloat
#undef RegisterClock
}

// @0x827B3B28. Copy every menu scalar into the live blended environment.
void DebugComponent::DebugToManager()
{
    mpEnvironmentManager->mfTimeOfDay = ClockToSeconds(muTimeOfDay_HH, muTimeOfDay_MM, muTimeOfDay_SS);
    // ARTIST branches only for a positive old delta; unordered values negate.
    if (mpEnvironmentManager->mfTimeOfDayDelta > 0.0f)
        mpEnvironmentManager->mfTimeOfDayDelta = mfTimeOfDayDelta;
    else
        mpEnvironmentManager->mfTimeOfDayDelta = -mfTimeOfDayDelta;
    mpEnvironmentManager->mfCloudDelta = mfCloudDelta;

    mpEnvironmentManager->mScattering.mv3SkyTopColour = Vector3(mfSkyTopColour_r, mfSkyTopColour_g, mfSkyTopColour_b);
    mpEnvironmentManager->mScattering.mv3SkyHorColour = Vector3(mfSkyHorColour_r, mfSkyHorColour_g, mfSkyHorColour_b);
    mpEnvironmentManager->mScattering.mv3SkySunColour = Vector3(mfSkySunColour_r, mfSkySunColour_g, mfSkySunColour_b);
    mpEnvironmentManager->mScattering.mfSkyHorPow = mfSkyHorPow;
    mpEnvironmentManager->mScattering.mfSkySunPow = mfSkySunPow;
    mpEnvironmentManager->mScattering.mfSkyDrk = mfSkyDrk;
    mpEnvironmentManager->mScattering.mfSkyHorBleedScl = mfSkyHorBleedScl;
    mpEnvironmentManager->mScattering.mfSkyHorBleedPow = mfSkyHorBleedPow;
    mpEnvironmentManager->mScattering.mfSkySunBleedPow = mfSkySunBleedPow;

    mpEnvironmentManager->mScattering.mv3ScattTopColour.Set(mfScattTopColour_r, mfScattTopColour_g, mfScattTopColour_b);
    mpEnvironmentManager->mScattering.mv3ScattHorColour.Set(mfScattHorColour_r, mfScattHorColour_g, mfScattHorColour_b);
    mpEnvironmentManager->mScattering.mv3ScattSunColour.Set(mfScattSunColour_r, mfScattSunColour_g, mfScattSunColour_b);
    mpEnvironmentManager->mScattering.mfScattHorPow = mfScattHorPow;
    mpEnvironmentManager->mScattering.mfScattSunPow = mfScattSunPow;
    mpEnvironmentManager->mScattering.mfScattDrk = mfScattDrk;
    mpEnvironmentManager->mScattering.mfScattHorBleedScl = mfScattHorBleedScl;
    mpEnvironmentManager->mScattering.mfScattHorBleedPow = mfScattHorBleedPow;
    mpEnvironmentManager->mScattering.mfScattSunBleedPow = mfScattSunBleedPow;
    mpEnvironmentManager->mScattering.mafScattDist[0] = mafScattDist[0];
    mpEnvironmentManager->mScattering.mafScattDist[1] = mafScattDist[1];
    mpEnvironmentManager->mScattering.mfScattPow = mfScattPow;
    mpEnvironmentManager->mScattering.mfScattCap = mfScattCap;

    mpEnvironmentManager->mLighting.mv3KeyLightColour = Vector3(mfKeyLightColour_r, mfKeyLightColour_g, mfKeyLightColour_b);
    mpEnvironmentManager->mLighting.mv3SpecularColour = Vector3(mfSpecularColour_r, mfSpecularColour_g, mfSpecularColour_b);
    mpEnvironmentManager->mLighting.mv3KeyFillColour = Vector3(mfKeyFillColour_r, mfKeyFillColour_g, mfKeyFillColour_b);
    mpEnvironmentManager->mLighting.mv3ShadowFillColour = Vector3(mfShadowFillColour_r, mfShadowFillColour_g, mfShadowFillColour_b);
    mpEnvironmentManager->mLighting.mv3RightFillColour = Vector3(mfRightFillColour_r, mfRightFillColour_g, mfRightFillColour_b);
    mpEnvironmentManager->mLighting.mv3LeftFillColour.Set(mfLeftFillColour_r, mfLeftFillColour_g, mfLeftFillColour_b);
    mpEnvironmentManager->mLighting.mv3UpFillColour.Set(mfUpFillColour_r, mfUpFillColour_g, mfUpFillColour_b);
    mpEnvironmentManager->mLighting.mv3DownFillColour.Set(mfDownFillColour_r, mfDownFillColour_g, mfDownFillColour_b);
    mpEnvironmentManager->mLighting.mfAmbientIrradianceScale = mfAmbientIrradianceScale;

    mpEnvironmentManager->mClouds.mafLayerDensity[0] = mafCloudLayerDensity[0];
    mpEnvironmentManager->mClouds.mafLayerDensity[1] = mafCloudLayerDensity[1];
    mpEnvironmentManager->mClouds.mafLayerFeathering[0] = mafCloudLayerFeathering[0];
    mpEnvironmentManager->mClouds.mafLayerFeathering[1] = mafCloudLayerFeathering[1];
    mpEnvironmentManager->mClouds.mafLayerOpacity[0] = mafCloudLayerOpacity[0];
    mpEnvironmentManager->mClouds.mafLayerOpacity[1] = mafCloudLayerOpacity[1];
    mpEnvironmentManager->mClouds.mav3LayerDarkColour[0].Set(mfCloudLayerDarkColourR, mfCloudLayerDarkColourG, mfCloudLayerDarkColourB);
    mpEnvironmentManager->mClouds.mav3LayerLiteColour[0].Set(mfCloudLayerLiteColourR, mfCloudLayerLiteColourG, mfCloudLayerLiteColourB);

    mpEnvironmentManager->mfSunTiltAtHorizon = mfSunTiltAtHorizon;
    mpEnvironmentManager->mfSunTiltAtMidday = mfSunTiltAtMidday;

    // ARTIST only publishes the clamp when the lower-bound hour is non-zero.
    if (muSunElevTodLBoundHH != 0)
    {
        mpEnvironmentManager->mfSunElevTodLBound = ClockToSeconds(muSunElevTodLBoundHH,
                                                      muSunElevTodLBoundMM,
                                                      muSunElevTodLBoundSS);
        mpEnvironmentManager->mfSunElevTodUBound = ClockToSeconds(muSunElevTodUBoundHH,
                                                      muSunElevTodUBoundMM,
                                                      muSunElevTodUBoundSS);
    }
}

// @0x827BFC80. Refresh the menu mirror from the manager's current blended data.
void DebugComponent::ManagerToDebug()
{
    // DWARF has no locals here: ARTIST re-reads mpEnvironmentManager (0x827BFCAC lwz r11, 0xC(r31)) after the HH_MM_SS call.

    HH_MM_SS(muTimeOfDay_HH, muTimeOfDay_MM, muTimeOfDay_SS, mpEnvironmentManager->mfTimeOfDay);
    mfTimeOfDayDelta = std::fabs(mpEnvironmentManager->mfTimeOfDayDelta);
    mfCloudDelta = mpEnvironmentManager->mfCloudDelta;

    mfSkyTopColour_r = mpEnvironmentManager->mScattering.mv3SkyTopColour.X();
    mfSkyTopColour_g = mpEnvironmentManager->mScattering.mv3SkyTopColour.Y();
    mfSkyTopColour_b = mpEnvironmentManager->mScattering.mv3SkyTopColour.Z();
    mfSkyHorColour_r = mpEnvironmentManager->mScattering.mv3SkyHorColour.X();
    mfSkyHorColour_g = mpEnvironmentManager->mScattering.mv3SkyHorColour.Y();
    mfSkyHorColour_b = mpEnvironmentManager->mScattering.mv3SkyHorColour.Z();
    mfSkySunColour_r = mpEnvironmentManager->mScattering.mv3SkySunColour.X();
    mfSkySunColour_g = mpEnvironmentManager->mScattering.mv3SkySunColour.Y();
    mfSkySunColour_b = mpEnvironmentManager->mScattering.mv3SkySunColour.Z();
    mfSkyHorPow = mpEnvironmentManager->mScattering.mfSkyHorPow;
    mfSkySunPow = mpEnvironmentManager->mScattering.mfSkySunPow;
    mfSkyDrk = mpEnvironmentManager->mScattering.mfSkyDrk;
    mfSkyHorBleedScl = mpEnvironmentManager->mScattering.mfSkyHorBleedScl;
    mfSkyHorBleedPow = mpEnvironmentManager->mScattering.mfSkyHorBleedPow;
    mfSkySunBleedPow = mpEnvironmentManager->mScattering.mfSkySunBleedPow;

    mfScattTopColour_r = mpEnvironmentManager->mScattering.mv3ScattTopColour.X();
    mfScattTopColour_g = mpEnvironmentManager->mScattering.mv3ScattTopColour.Y();
    mfScattTopColour_b = mpEnvironmentManager->mScattering.mv3ScattTopColour.Z();
    mfScattHorColour_r = mpEnvironmentManager->mScattering.mv3ScattHorColour.X();
    mfScattHorColour_g = mpEnvironmentManager->mScattering.mv3ScattHorColour.Y();
    mfScattHorColour_b = mpEnvironmentManager->mScattering.mv3ScattHorColour.Z();
    mfScattSunColour_r = mpEnvironmentManager->mScattering.mv3ScattSunColour.X();
    mfScattSunColour_g = mpEnvironmentManager->mScattering.mv3ScattSunColour.Y();
    mfScattSunColour_b = mpEnvironmentManager->mScattering.mv3ScattSunColour.Z();
    mfScattHorPow = mpEnvironmentManager->mScattering.mfScattHorPow;
    mfScattSunPow = mpEnvironmentManager->mScattering.mfScattSunPow;
    mfScattDrk = mpEnvironmentManager->mScattering.mfScattDrk;
    mfScattHorBleedScl = mpEnvironmentManager->mScattering.mfScattHorBleedScl;
    mfScattHorBleedPow = mpEnvironmentManager->mScattering.mfScattHorBleedPow;
    mfScattSunBleedPow = mpEnvironmentManager->mScattering.mfScattSunBleedPow;
    mafScattDist[0] = mpEnvironmentManager->mScattering.mafScattDist[0];
    mafScattDist[1] = mpEnvironmentManager->mScattering.mafScattDist[1];
    mfScattPow = mpEnvironmentManager->mScattering.mfScattPow;
    mfScattCap = mpEnvironmentManager->mScattering.mfScattCap;

    mfKeyLightColour_r = mpEnvironmentManager->mLighting.mv3KeyLightColour.X();
    mfKeyLightColour_g = mpEnvironmentManager->mLighting.mv3KeyLightColour.Y();
    mfKeyLightColour_b = mpEnvironmentManager->mLighting.mv3KeyLightColour.Z();
    mfSpecularColour_r = mpEnvironmentManager->mLighting.mv3SpecularColour.X();
    mfSpecularColour_g = mpEnvironmentManager->mLighting.mv3SpecularColour.Y();
    mfSpecularColour_b = mpEnvironmentManager->mLighting.mv3SpecularColour.Z();
    mfKeyFillColour_r = mpEnvironmentManager->mLighting.mv3KeyFillColour.X();
    mfKeyFillColour_g = mpEnvironmentManager->mLighting.mv3KeyFillColour.Y();
    mfKeyFillColour_b = mpEnvironmentManager->mLighting.mv3KeyFillColour.Z();
    mfShadowFillColour_r = mpEnvironmentManager->mLighting.mv3ShadowFillColour.X();
    mfShadowFillColour_g = mpEnvironmentManager->mLighting.mv3ShadowFillColour.Y();
    mfShadowFillColour_b = mpEnvironmentManager->mLighting.mv3ShadowFillColour.Z();
    mfRightFillColour_r = mpEnvironmentManager->mLighting.mv3RightFillColour.X();
    mfRightFillColour_g = mpEnvironmentManager->mLighting.mv3RightFillColour.Y();
    mfRightFillColour_b = mpEnvironmentManager->mLighting.mv3RightFillColour.Z();
    mfLeftFillColour_r = mpEnvironmentManager->mLighting.mv3LeftFillColour.X();
    mfLeftFillColour_g = mpEnvironmentManager->mLighting.mv3LeftFillColour.Y();
    mfLeftFillColour_b = mpEnvironmentManager->mLighting.mv3LeftFillColour.Z();
    mfUpFillColour_r = mpEnvironmentManager->mLighting.mv3UpFillColour.X();
    mfUpFillColour_g = mpEnvironmentManager->mLighting.mv3UpFillColour.Y();
    mfUpFillColour_b = mpEnvironmentManager->mLighting.mv3UpFillColour.Z();
    mfDownFillColour_r = mpEnvironmentManager->mLighting.mv3DownFillColour.X();
    mfDownFillColour_g = mpEnvironmentManager->mLighting.mv3DownFillColour.Y();
    mfDownFillColour_b = mpEnvironmentManager->mLighting.mv3DownFillColour.Z();
    mfAmbientIrradianceScale = mpEnvironmentManager->mLighting.mfAmbientIrradianceScale;

    mafCloudLayerDensity[0] = mpEnvironmentManager->mClouds.mafLayerDensity[0];
    mafCloudLayerDensity[1] = mpEnvironmentManager->mClouds.mafLayerDensity[1];
    mafCloudLayerFeathering[0] = mpEnvironmentManager->mClouds.mafLayerFeathering[0];
    mafCloudLayerFeathering[1] = mpEnvironmentManager->mClouds.mafLayerFeathering[1];
    mafCloudLayerOpacity[0] = mpEnvironmentManager->mClouds.mafLayerOpacity[0];
    mafCloudLayerOpacity[1] = mpEnvironmentManager->mClouds.mafLayerOpacity[1];
    mfCloudLayerDarkColourR = mpEnvironmentManager->mClouds.mav3LayerDarkColour[0].X();
    mfCloudLayerDarkColourG = mpEnvironmentManager->mClouds.mav3LayerDarkColour[0].Y();
    mfCloudLayerDarkColourB = mpEnvironmentManager->mClouds.mav3LayerDarkColour[0].Z();
    mfCloudLayerLiteColourR = mpEnvironmentManager->mClouds.mav3LayerLiteColour[0].X();
    mfCloudLayerLiteColourG = mpEnvironmentManager->mClouds.mav3LayerLiteColour[0].Y();
    mfCloudLayerLiteColourB = mpEnvironmentManager->mClouds.mav3LayerLiteColour[0].Z();

    mfSunTiltAtHorizon = mpEnvironmentManager->mfSunTiltAtHorizon;
    mfSunTiltAtMidday = mpEnvironmentManager->mfSunTiltAtMidday;

    // The zero hour is the component's one-shot initialization sentinel.
    if (muSunElevTodLBoundHH == 0)
    {
        HH_MM_SS(muSunElevTodLBoundHH, muSunElevTodLBoundMM, muSunElevTodLBoundSS,
                 mpEnvironmentManager->mfSunElevTodLBound);
        HH_MM_SS(muSunElevTodUBoundHH, muSunElevTodUBoundMM, muSunElevTodUBoundSS,
                 mpEnvironmentManager->mfSunElevTodUBound);
    }
}

// @0x827C7760.
void DebugComponent::Update()
{
    if (mbGetJunkyardKeyLightDirection)
    {
        mafJunkyardKeyLightDirection[0] = mpEnvironmentManager->mOverrideKeyLightDirection.GetX();
        mafJunkyardKeyLightDirection[1] = mpEnvironmentManager->mOverrideKeyLightDirection.GetY();
        mafJunkyardKeyLightDirection[2] = mpEnvironmentManager->mOverrideKeyLightDirection.GetZ();
    }

    if (mbOverrideJunkyardKeyLightDirection)
    {
        Vector3 lKeyLightDirection = rw::math::vpu::Normalize(Vector3(
            mafJunkyardKeyLightDirection[0], mafJunkyardKeyLightDirection[1],
            mafJunkyardKeyLightDirection[2]));
        if (lKeyLightDirection.GetY() > 0.98900002f) // 0x820CBD70
            lKeyLightDirection.SetY(0.98900002f); // 0x820CBD70
        if (lKeyLightDirection.GetY() < -0.98900002f) // 0x820CBDB0
            lKeyLightDirection.SetY(-0.98900002f); // 0x820CBDB0
        mpEnvironmentManager->mOverrideKeyLightDirection = lKeyLightDirection;
    }

    if (mbCalculateJunkyardKeyLightDirectionFromTime)
    {
        Vector3 lKeyLightDirection = ComputeKeyLightDirection(
            // ARTIST reads the time offset at 0x820CAA7C and conversion factor at 0x820CAA78.
            (mpEnvironmentManager->mfTimeOfDay - 23400.0f) * 0.000072722054f,
            mpEnvironmentManager->mfSunRigRotation,
            mpEnvironmentManager->mfSunTiltAtHorizon,
            mpEnvironmentManager->mfSunTiltAtMidday);
        mafJunkyardKeyLightDirection[0] = lKeyLightDirection.GetX();
        mafJunkyardKeyLightDirection[1] = lKeyLightDirection.GetY();
        mafJunkyardKeyLightDirection[2] = lKeyLightDirection.GetZ();
    }

    mpEnvironmentManager->UpdateFromTool(mbUpdateValuesFromTool);
    if (mbUpdateValuesFromTool)
    {
        ManagerToDebug();
        return;
    }

    mpEnvironmentManager->Pause(!mbSimulateTimeOfDay);
    if (mbSimulateTimeOfDay)
        ManagerToDebug();
    else
        DebugToManager();
}

// @0x827C79A0.
void DebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay)
{
    if (!mbPrintDebugInfo)
        return;

    const Dictionary::SeasonData* lpSeasonData = 0;   // DWARF :180

    // ARTIST 0x827C79D4 calls GetMemoryResource first and tests its result (0x827C79D8).
    {
        const Dictionary* lpDictionary = mpEnvironmentManager->mDictionaryPtr.GetMemoryResource();   // DWARF :183
        if (lpDictionary != 0 && mpEnvironmentManager->miCurrSeason >= 0)
        {
            const int liSeasonIdx = mpEnvironmentManager->maiSeasons[mpEnvironmentManager->miCurrSeason];   // DWARF :193
            if (liSeasonIdx >= 0)
                lpSeasonData = &lpDictionary->mpSeasonDatii[liSeasonIdx];
        }
    }

    char lacBuffer[1024];   // DWARF :204
    char lacTOD[32];        // DWARF :205
    BuildTimeOfDay(lacTOD, mpEnvironmentManager->mfTimeOfDay);

    CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "TOD: %s", lacTOD);
    lpDisplay->DrawText(lacBuffer, 360.0f, 535.0f, 15.0f, rw::RGBA(255, 255, 255, 255));   // 360.0f 0x82004928, 535.0f 0x820CC660, 15.0f 0x820047C4
    if (lpSeasonData != 0)
    {
        CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "Season: %s", lpSeasonData->macBundle);
        lpDisplay->DrawText(lacBuffer, 360.0f, 550.0f, 15.0f, rw::RGBA(255, 255, 255, 255));   // 360.0f 0x82004928, 550.0f 0x8202F090, 15.0f 0x820047C4
        CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "CCubes: %s", lpSeasonData->macColourCubesBundle);
        lpDisplay->DrawText(lacBuffer, 360.0f, 565.0f, 15.0f, rw::RGBA(255, 255, 255, 255));   // 360.0f 0x82004928, 565.0f 0x820CC63C, 15.0f 0x820047C4
    }
    else
    {
        CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "Season: %s", "NONE");
        lpDisplay->DrawText(lacBuffer, 360.0f, 550.0f, 15.0f, rw::RGBA(255, 255, 255, 255));   // 360.0f 0x82004928, 550.0f 0x8202F090, 15.0f 0x820047C4
        CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "CCubes: %s", "NONE");
        lpDisplay->DrawText(lacBuffer, 360.0f, 565.0f, 15.0f, rw::RGBA(255, 255, 255, 255));   // 360.0f 0x82004928, 565.0f 0x820CC63C, 15.0f 0x820047C4
    }
}

} // namespace EnvironmentSettings
} // namespace BrnWorld

#undef CGS_ARTIST_FILE
