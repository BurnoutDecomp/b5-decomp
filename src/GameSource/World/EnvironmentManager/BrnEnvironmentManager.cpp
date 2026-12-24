#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS // ARTIST 0x827C3048 and 0x827C30E8 use the absolute ResourcePtr assertion path.
#include "GameSource/World/EnvironmentManager/BrnEnvironmentManager.h"
#include <vectorintrinsics.h>
#include "rw/math/vpu/vector2_operation.h"
#include "rw/math/vpu/vector3_operation.h"
#include "rw/math/vpu/vector4_operation.h"
#include "GameSource/World/EnvironmentSettings/BrnEnvironmentSettings.h"  // ParseEnvironmentFile
#include "SharedClasses/World/BrnEnvironmentUtil.h"                       // ComputeKeyLightDirection
#include "SharedClasses/Graphics/BrnEffectsData.h"                        // BrnEffectsFrame + BrnEffects::{Bloom,Vignette,Tint}Data
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "GameSource/World/BrnWorldModuleIO.h"               // BrnWorldIO::UpdateOutputBuffer (LockForWrite / GetEffectsEnvironmentInterface)
#include "SharedClasses/World/BrnEnvironmentTimeLine.h"      // TimeLine + TimeLine::LocationData (group envdata's header)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // CgsDev::Log::WriteToLog -- the [env] bring-up diagnostic

// ---- the streaming half (envstream, wave 2026-08-16) -----------------------------------
#include "SharedClasses/World/BrnEnvironmentDictionary.h"   // Dictionary + SeasonData/LocationData
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueue.h"        // RequestInterface<4096>
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueueImpl.h"    // RequestInterface<N>::AcquireResource (header-inline)
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"  // AcquireResourceRequest/Response
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"        // CgsResource::ID::HashString
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                  // CgsCore::SPrintf
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"

#include <cmath>     // sqrtf / std::cos / std::sin
#include <cstdio>    // fopen / fscanf / fclose (the console's d:\Season.txt override)
#include <cstring>   // memset / memcpy / strcmp
#include <cstdlib>   // strtod (ReadJunkyardLightingData)
#undef CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS
namespace
{
    // ---- X360 rodata, all dumped from BURNOUT_X360_ARTIST.XEX with headless IDA 9.3 --------
    // The times are SECONDS OF DAY and the sun-rig angles are DEGREES, which is what makes
    // these readable: 46800 = 13:00, 64800 = 18:00, 28800..61200 = 08:00..17:00,
    // 32400..57600 = 09:00..16:00.
    const f32 KF_DEF_SEASON_BLEND_DELTA        = 0.019999999f;   // flt_82005574
    const f32 KF_DEF_TIME_OF_DAY               = 46800.0f;       // flt_820CA580  (13:00)
    const f32 KF_DEF_TIME_OF_DAY_DELTA         = 54.0f;          // flt_820CA584
    const f32 KF_DEF_CLOUD_DELTA               = 15.0f;          // flt_820047C4
    const f32 KF_SUN_RIG_ROTATION              = 45.0f;          // flt_820CA58C  (degrees)
    const f32 KF_SUN_TILT_AT_HORIZON           = 20.0f;          // flt_820CA5A8  (degrees)
    const f32 KF_SUN_TILT_AT_MIDDAY            = 50.0f;          // flt_820138DC  (degrees)
    const f32 KF_DEF_WHITE_LEVEL               = 0.5f;           // flt_82001DA0

    // ARTIST CRT initializer 82C6AA08..AA44 writes unk_8300F410.
    // The Y lane comes from 820CBDB0 (BF7D2F1B); the other lanes are zero.
    const Vector3 K_DEFAULT_JUNKYARD_KEY_LIGHT_DIRECTION(0.0f, -0.9890000224113464f, 0.0f);

    // (The hand-rolled KU_RANDOM_* / KU_RECEIVER_QUEUE_* constants and the two local
    // E_STREAMOUT_DONE / E_SETUPSEASONSBLEND_DONE s32s that used to live here are RETIRED
    // 2026-08-16 -- Construct now calls mReceiverQueue.Construct() / mRandom.Construct(),
    // and the stage enumerators are the class's own DWARF enums. See the note in Construct.)

    // ---- STEP 9 (group envblend): the rest of the two stage machines + the blend rodata ----
    // EBlendMode, DecFIGS BrnEnvironmentManager.h:333. The DecFIGS enum stops at PAUSED = 2;
    // the X360 SetupBlend @0x827D4FE8 switches on FOUR values and the committed UpdateFromTool
    // @0x827B0DA8 writes the fourth, so it is spelled as a reserved constant, NOT invented as a
    // fifth enumerator.
    const s32 E_BLENDMODE_TIMEOFDAY = 0;
    const s32 E_BLENDMODE_SEASONS   = 1;
    const s32 E_BLENDMODE_PAUSED    = 2;
    const s32 KI_BLENDMODE_TOOL     = 3;

    // ESetupSeasonsBlendStage, DecFIGS BrnEnvironmentManager.h:360 (DONE == 4 is above).
    const s32 E_SETUPSEASONSBLEND_START        = 0;
    const s32 E_SETUPSEASONSBLEND_WF_STREAMOUT = 1;
    const s32 E_SETUPSEASONSBLEND_WF_STREAMIN  = 2;
    const s32 E_SETUPSEASONSBLEND_BLEND        = 3;

    // ---- rodata the blend slice loads, all dumped from the ARTIST image --------------------
    const f32 KF_ZERO               = 0.0f;         // flt_82001CC0
    const f32 KF_ONE                = 1.0f;         // flt_82001C98
    const f32 KF_DEGREES_TO_RADIANS = 0.017453292f; // flt_820CA158 (Update's cloud-direction angle)
    // Update's cloud-layer wind divisor: the console reciprocates flt_820CA5B0[0] == 3.0f with
    // vrefp + two Newton-Raphson refinements and multiplies, which is a plain divide by 3 here.
    const f32 KF_CLOUD_WIND_DIVISOR = 3.0f;         // flt_820CA5B0

    // ---- GenerateEffects @0x827BE698: the weights its "no keyframe / defaults" arm writes ---
    // A slot with no bracketing keyframe contributes NOTHING to the arbitrator's bloom /
    // vignette blend (weight 0), but it still contributes its default colour cube at a
    // quarter weight -- one full unit shared across the layer's four slots.
    const f32 KF_DEF_EFFECTS_LAYER_WEIGHT      = 0.0f;   // flt_82001CC0 (bloom + vignette weight)
    const f32 KF_DEF_EFFECTS_LAYER_TINT_WEIGHT = 0.25f;  // flt_82003F40 (tint weight)

}

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnWorld::EnvironmentSettings::EnvironmentManager::UpdateFromTool             @ 0x827B0DA8
//   BrnWorld::EnvironmentSettings::EnvironmentManager::DiscardCurrSeason          @ 0x827B0E50
//   BrnWorld::EnvironmentSettings::EnvironmentManager::ResourcePointerAssertThingy@ 0x827C30E8
//   BrnWorld::EnvironmentSettings::EnvironmentManager::PerformBlend               @ 0x827B0EB8
//   BrnWorld::EnvironmentSettings::EnvironmentManager::SetupUpdateFromToolBlend   @ 0x827C5018
//
// The baked asserts fire the plain-string Begin/Fire/End sequence (rendered here as
// CGS_ASSERT); the X360-baked file/line are discarded per project convention. The typo
// "Tyring" is reproduced verbatim from the ARTIST rodata.

#include <cstdlib>   // [DIAG] getenv (BRN_ENV_DIAG)

// ARTIST's baked __FILE__ is a string literal; the `static const char[]` array form changes the order in which
// the XDK hoists the assert literals.
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EnvironmentManager/BrnEnvironmentManager.cpp"

namespace BrnWorld
{
namespace EnvironmentSettings
{

// DWARF BrnEnvironmentManager.cpp:49 (ARTIST 0x82F307EC).
static const char* KAC_JUNKYARD_LIGHTING_DATA_FILENAME = "ENVIRONMENTSETTINGS/JUNKYARDLIGHTING.DAT";
// DWARF BrnEnvironmentManager.cpp:51; ARTIST reads the variable at 0x82F307F0.
static f32 KF_JUNKYARD_TIME_OF_DAY_SECONDS = 64800.0f;

EnvironmentManager::EnvironmentManager()
{
    // ARTIST 827DE8A8 constructs the four ResourcePtr members and mAsyncOp.
    // Their real C++ constructors perform those stores in declaration order.
}


// @ 0x827B0D08. Normal environment pause transition. This is deliberately a
// separate state machine from UpdateFromTool below: normal pause owns the DWARF
// E_BLENDMODE_PAUSED value (2), while the tool refresh uses the unnamed value 3.
bool EnvironmentManager::Pause(bool lbPause)
{
    if (meBlendMode < E_BLENDMODE_PAUSED)
    {
        if (lbPause)
        {
            meBlendModePaused = meBlendMode;
            meBlendMode = E_BLENDMODE_PAUSED;
        }
        return false;
    }
    else
    {
        if (!lbPause)
        {
            CGS_ASSERT_AT(meBlendMode == E_BLENDMODE_PAUSED, "Tyring to unpause a blocking op", CGS_ARTIST_FILE, 636);
            meBlendMode = meBlendModePaused;
        }
        return true;
    }
}

// @ 0x827B0DA8. Tool-driven blend/pause transition.
//   meBlendMode >= 3  -> already in a blocking op: on unpause (lbPause == false) restore
//                         the saved state (asserting the state really is the reserved 3),
//                         and report the blocking state (true).
//   meBlendMode <  3  -> on pause (lbPause == true) stash the current state, enter the
//                         reserved blocking state 3, and reset the tool-update frame gate;
//                         report not-blocking (false).
bool EnvironmentManager::UpdateFromTool(bool lbPause)
{
    // The tool's blocking state is 3, one past the DWARF EBlendMode's last enumerator, and it
    // saves the interrupted mode in its own word (0x500), not in meBlendModePaused (0x4FC).
    const EBlendMode KE_BLENDMODE_TOOL_BLOCKING = static_cast<EBlendMode>(3);

    if (meBlendMode < KE_BLENDMODE_TOOL_BLOCKING)
    {
        if (lbPause)
        {
            meBlendModeBeforeTool    = meBlendMode;
            meBlendMode              = KE_BLENDMODE_TOOL_BLOCKING;
            miToolUpdateFrameCounter = 0;
        }
        return false;
    }
    else
    {
        if (!lbPause)
        {
            CGS_ASSERT_AT(meBlendMode == KE_BLENDMODE_TOOL_BLOCKING, "Tyring to unpause a blocking op", CGS_ARTIST_FILE, 675);
            meBlendMode = meBlendModeBeforeTool;
        }
        return true;
    }
}

// @ 0x827B0E50. Commit the pending season swap once the stream-in has finished.
void EnvironmentManager::DiscardCurrSeason()
{
    CGS_ASSERT_AT(meStreamInStage == E_STREAMIN_DONE,
        "meStreamInStage == E_STREAMIN_DONE", CGS_ARTIST_FILE, 1287 /* ARTIST 0x827B0E78 */);


    // Rewind the stream-OUT stage machine to START and point it at the season that is
    // being discarded. (0x444/0x448 were previously mis-named muCurrSeasonRef /
    // mbCurrSeason; Construct writes E_STREAMOUT_DONE into 0x444, which is what
    // identifies the pair -- see the header banner.)
    const s32 liCurrSeason = miCurrSeason;
    meStreamOutStage  = E_STREAMOUT_START;
    muStreamOutTarget = static_cast<u8>(liCurrSeason);
}

// ResourcePointerAssertThingy is now the one-line member TEMPLATE in BrnEnvironmentManager.h
// (@0x827C30E8 for T = Keyframe, @0x827C3048 for T = Dictionary -- the X360 emitted one
// out-of-line copy of CgsResource::ResourcePtr<T>::GetMemoryResource()'s null-resource assert,
// CgsResourcePtr.h line 581, per instantiated T). The manager reaches it with T = TimeLine for
// maSeasonPtrs (SetupTimeOfDayBlend / SetupSeasonsBlend / SetupBlend / Prepare), so a single
// Keyframe-only out-of-line body can no longer serve every call site.

// @ 0x827B0EB8. Blend the four source keyframes of a blend frame into the manager's
// current-environment sub-blocks. Each of scattering / lighting / clouds is the
// per-element weighted sum A0*w0 + A1*w1 + A2*w2 + A3*w3 of the four sources'
// corresponding sub-block (the four keyframes are the bracketing time-of-day/season
// pair pairs; the weights come from the blend frame). The X360 loads all four weights
// fresh for each sub-block call; the interleaved (value, weight) argument order matches
// the four GPR (value) + four FPR (weight) register split in the asm.
void EnvironmentManager::PerformBlend(BlendFrame& lrBlendFrame)
{
    mScattering.SetToBlend(lrBlendFrame.mapKeyframes[0]->mScattering, lrBlendFrame.mafWeights[0],
                           lrBlendFrame.mapKeyframes[1]->mScattering, lrBlendFrame.mafWeights[1],
                           lrBlendFrame.mapKeyframes[2]->mScattering, lrBlendFrame.mafWeights[2],
                           lrBlendFrame.mapKeyframes[3]->mScattering, lrBlendFrame.mafWeights[3]);
    mLighting.SetToBlend(lrBlendFrame.mapKeyframes[0]->mLighting, lrBlendFrame.mafWeights[0],
                         lrBlendFrame.mapKeyframes[1]->mLighting, lrBlendFrame.mafWeights[1],
                         lrBlendFrame.mapKeyframes[2]->mLighting, lrBlendFrame.mafWeights[2],
                         lrBlendFrame.mapKeyframes[3]->mLighting, lrBlendFrame.mafWeights[3]);
    mClouds.SetToBlend(lrBlendFrame.mapKeyframes[0]->mClouds, lrBlendFrame.mafWeights[0],
                       lrBlendFrame.mapKeyframes[1]->mClouds, lrBlendFrame.mafWeights[1],
                       lrBlendFrame.mapKeyframes[2]->mClouds, lrBlendFrame.mafWeights[2],
                       lrBlendFrame.mapKeyframes[3]->mClouds, lrBlendFrame.mafWeights[3]);
}

// @ 0x827C5018. Tool blend setup. Once every 30 frames (miToolUpdateFrameCounter gate)
// re-parse the light-setup text file into a fresh keyframe and stamp four copies of it
// into the manager's tool-keyframe slots; then point the blend frame at those four slots
// with an equal 0.25 weight each. Returns whether the file was re-read this frame.
bool EnvironmentManager::SetupUpdateFromToolBlend(BlendFrame& lrBlendFrame, BrnWorldIO::UpdateOutputBuffer* lpOutput)
{
    const bool lbReloaded = (miToolUpdateFrameCounter == 0);
    miToolUpdateFrameCounter = (miToolUpdateFrameCounter + 1u) % 30u;

    if (lbReloaded)
    {
        Keyframe lKeyframe;
        lKeyframe.Construct();

        // Scratch out-params the parser fills; only the keyframe is kept (the colour-cube
        // name/weight arrays and the debug name are discarded on the tool path).
        char  lacColourCubes[4][256] = { "", "", "", "" };
        float lafColourCubeWeights[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        char  lacName[256];

        ParseEnvironmentFile(mfTimeOfDay,
                             lacColourCubes,
                             lafColourCubeWeights,
                             lKeyframe.mBloom,
                             lKeyframe.mVignette,
                             lacName,
                             lKeyframe.mScattering,
                             lKeyframe.mLighting,
                             lKeyframe.mClouds,
                             "d:\\LightSetup.txt");

        maToolKeyframes[0] = lKeyframe;
        maToolKeyframes[1] = lKeyframe;
        maToolKeyframes[2] = lKeyframe;
        maToolKeyframes[3] = lKeyframe;
    }

    for (int liIndex = 0; liIndex < 4; ++liIndex)
    {
        lrBlendFrame.mapKeyframes[liIndex] = &maToolKeyframes[liIndex];
        lrBlendFrame.mafWeights[liIndex]   = 0.25f;
    }

    return lbReloaded;
}

// DWARF BrnEnvironmentManager.cpp:28. Rewinds the staged-prepare cursor to START and raises the
// release latch, then reports done (PS3 0xA4C844 returns 1). INLINED on the X360 into
// WorldModule::Release @0x827BCE58 stage 8 (`stw 0, 0(r11); stw 1, 4(r11)` on the embedded
// manager) by the unity TU; member pair per the IDA-applied struct names in Prepare @0x827D49A8.
bool EnvironmentManager::Release()
{
    mePrepareStage = E_PREPARE_START;
    meReleaseStage = E_RELEASE_DONE;   // the release latch the X360 raises (stage word 1)
    return true;
}

}   // namespace EnvironmentSettings   -- closed so the three X360 file-scope tweakable globals can
}   // namespace BrnWorld              -- be defined where the DWARF says they live (see below).

// ---------------------------------------------------------------------------------------------
// gfSpecularScale -- X360 0x82F307E8, GLOBAL scope, defined in THIS translation unit.
//
// The DecFIGS DWARF for this very file is explicit about all three of the environment tweakables:
//   references/DecFIGS/dwarfdump/GameSource/World/EnvironmentManager/BrnEnvironmentManager.cpp:889
//     namespace :: {  extern float32_t gfBloomLuminanceScale;   // BrnEnvironmentManager.cpp:37
//                     extern float32_t gfBloomThresholdScale;   // BrnEnvironmentManager.cpp:38
//                     extern float32_t gfSpecularScale;     }   // BrnEnvironmentManager.cpp:39
// i.e. `namespace ::` == the global namespace, and the definitions sit at lines 37-39 of
// BrnEnvironmentManager.cpp. They are GLOBALS, not constants: EnvironmentManager::Construct
// @0x827CA408 takes the address of each (`lis/addi ... gfSpecularScale@l` @0x827CA914) to register
// it as a CgsDev debug variable, and this function is the only reader of the specular one --
//   $ grep -rl "gfSpecularScale" .ida-exports/BURNOUT_X360_ARTIST.XEX/
//   .ida-exports/BURNOUT_X360_ARTIST.XEX/0x827D0098.json   <- GenerateShaderConstants (this read)
//   .ida-exports/BURNOUT_X360_ARTIST.XEX/0x827CA408.json   <- Construct (address-of)
//   $ grep -rn "gfSpecularScale" b5-decomp/src/     # only three COMMENTS, no definition anywhere
// so homing it here creates no split-brain. Value 1.0f in the shipped image (conductor idat dump,
// also recorded in BrnWorldModule.cpp:4290).
//
// Bloom scales are homed here with their original debug registrations. Their
// recovered 1.0 defaults are also attested in scratch/postfx_step4_bloom/DATA_NOTE.md.
// ---------------------------------------------------------------------------------------------
f32 gfSpecularScale = 1.0f;   // X360 0x82F307E8
f32 gfBloomLuminanceScale = 1.0f;   // X360 0x82F307E0; DWARF BrnEnvironmentManager.cpp:37
f32 gfBloomThresholdScale = 1.0f;   // X360 0x82F307E4; DWARF BrnEnvironmentManager.cpp:38

namespace BrnWorld
{
namespace EnvironmentSettings
{

// =============================================================================================
// @ 0x827D0098  BrnWorld::EnvironmentSettings::EnvironmentManager::GenerateShaderConstants
//
// Turn the manager's CURRENT (already blended) environment data into the 26 constants the world's
// vertex/pixel programs need. The only caller is WorldModule::SetupShaderConstantsBeforeRendering
// @0x827D1410, which pushes each out-param into ShaderConstantTable / BrnShaderConstantsFrame /
// BrnWorldIO::DispatchOutputBuffer -- see the attestation table above the declaration in the header.
//
// SIGNATURE. The Hex-Rays prototype's 63 arguments are the usual PPC over-count. The real shape is
// `this` + 26 references: r3 = this, r4..r10 = out-params 1..7, then one 8-byte parameter-save slot
// each from entrySP+0x50 upward (the 32-bit reference lands in the LOW word, +4, because the console
// is big-endian) -- so out-param N (N >= 8) is read back with `lwz rX, entrySP+0x54+8*(N-8)`. That is
// exactly 26 slots ending at entrySP+0xE4, and it matches the DWARF declaration
// (BrnEnvironmentManager.h:151 / :398) parameter-for-parameter, including the two trailing Vector3&.
// The parameter NAMES are the DWARF definition's
// (references/DecFIGS/dwarfdump/GameSource/World/EnvironmentManager/BrnEnvironmentManager.cpp:210).
//
// WHAT THE ASM DOES, in order (each line below is one contiguous run of the listing):
//   0x827D00C8-0x827D0190  the four SKY out-params. Each is three or four `lfs` into a stack quad
//                          plus one `stvx128`, i.e. a Vector4/Vector3 assignment.
//   0x827D0194-0x827D01F0  `if (mbSetScattColsFromSky)` (byte 0x6F4): copy the three sky colour
//                          vectors and their six scalars over the scattering ones -- a real WRITE
//                          BACK into mScattering, not a local.
//   0x827D01F4-0x827D02E8  the four SCATTERING out-params + ScattCoeffs
//                          (1/(far-near), near/(far-near), pow, cap); flt_82001C98 == 1.0f.
//   0x827D02EC-0x827D038C  the key light direction. `mbOverrideKeyLightDirection` (0x1234) hands the
//                          stored junkyard direction to BOTH outputs; otherwise ComputeKeyLightDirection
//                          runs TWICE -- first with the RAW time of day (-> lOutputUnbiasedKeyLightDirection)
//                          and then with the time of day clamped into the sun-elevation window by the
//                          fsel pair at 0x827D0350 / 0x827D0358 (-> lOutputKeyLightDirection). The DWARF
//                          confirms the split: the class also has CalcKeyLightDirection() and
//                          CalcKeyLightDirectionUnbiased() (BrnEnvironmentManager.h:154 / :157).
//   0x827D038C-0x827D0468  the straight 16-byte copies out of mLighting / mClouds and the three
//                          Vector2 pairs.
//   0x827D046C-0x827D04C8  lOutputCloud0ScaleAndOffset: two vperms + a vsldoi over the permute masks
//                          unk_82CDA400 / unk_82CDA3C0, decoded byte-by-byte in the comment below.
//   0x827D04CC-0x827D0504  `if (mbSetIrradianceFromSky)` (byte 0x6F5) -> ComputeIrradianceRigFromSky.
//   0x827D0508-0x827D0620  the six fill colours x mLighting.mfAmbientIrradianceScale ->
//                          GlobalIrradianceManager::ComputeIrradiance.
//   0x827D0624-0x827D0714  GetIrradianceMatrix(0/1/2) -> the three Matrix44 out-params, and
//                          mGlobalIrradianceManager+0xC0 (its average colour) -> the 25th out-param.
//   0x827D0718-0x827D08B4  the WHITE LEVEL pass (two different broadcast shapes, see below) and the
//                          gfSpecularScale multiply on the specular colour.
//   0x827D08B8-0x827D08C0  lfOutputWhiteLevel = mfWhiteLevel.
//
// PC DEVIATIONS: none behavioural. This is pure arithmetic on members; every VMX op above is a
// broadcast, a component multiply or a lane shuffle, spelled here as the scalar operation it
// performs. The one representational bridge is flagged inline at the ComputeIrradianceRigFromSky
// call (LightingData still stores its colours as f32[4], so the six Vector3& out-references cannot
// be formed without a cast -- see the FLAG there).
//
// NOTE FOR THE READER (not a deviation): Construct @0x827CA408 leaves mfWhiteLevel at 0.5f
// (flt_82001DA0), so once this function replaces PublishWorldShadingConstantsBringUp the published
// colours are HALF the hard-coded bring-up numbers and HDRConstants becomes (0.5, 2.0, 0, 0) instead
// of (1, 1, 0, 0); the post-fx tonemap divides the white level back out. The bring-up's own banner
// says as much ("with post-FX off, 1.0 is the only non-blowing value").
// =============================================================================================
void EnvironmentManager::GenerateShaderConstants(
        Vector4&  lOutputSkyTopColourDrk,
        Vector4&  lOutputSkyHorColourPow,
        Vector4&  lOutputSkySunColourPow,
        Vector3&  lOutputSkyHorBleedSclPow,
        Vector4&  lOutputScattTopColourDrk,
        Vector4&  lOutputScattHorColourPow,
        Vector4&  lOutputScattSunColourPow,
        Vector3&  lOutputScattHorBleedSclPow,
        Vector4&  lOutputScattCoeffs,
        Vector3&  lOutputKeyLightDirection,
        Vector3&  lOutputKeyLightColour,
        Vector3&  lOutputKeyLightSpecularColour,
        Vector3&  lOutputCloud0LiteColour,
        Vector3&  lOutputCloud1LiteColour,
        Vector3&  lOutputCloud0DarkColour,
        Vector3&  lOutputCloud1DarkColour,
        Vector4&  lOutputCloud0ScaleAndOffset,
        Vector2&  lOutputCloudOpacity,
        Vector2&  lOutputCloudDensity,
        Vector2&  lOutputCloudFeathering,
        f32&      lfOutputWhiteLevel,
        Matrix44& lOutputIrradianceMatrixR,
        Matrix44& lOutputIrradianceMatrixG,
        Matrix44& lOutputIrradianceMatrixB,
        Vector3&  lOutputAverageIrradianceColour,
        Vector3&  lOutputUnbiasedKeyLightDirection)
{
    lOutputSkyTopColourDrk = Vector4(mScattering.mv3SkyTopColour.X(), mScattering.mv3SkyTopColour.Y(), mScattering.mv3SkyTopColour.Z(), mScattering.mfSkyDrk);
    lOutputSkyHorColourPow = Vector4(mScattering.mv3SkyHorColour.X(), mScattering.mv3SkyHorColour.Y(), mScattering.mv3SkyHorColour.Z(), mScattering.mfSkyHorPow);
    lOutputSkySunColourPow = Vector4(mScattering.mv3SkySunColour.X(), mScattering.mv3SkySunColour.Y(), mScattering.mv3SkySunColour.Z(), mScattering.mfSkySunPow);
    lOutputSkyHorBleedSclPow = Vector3(mScattering.mfSkyHorBleedScl, mScattering.mfSkyHorBleedPow, mScattering.mfSkySunBleedPow);

    if (mbSetScattColsFromSky)
    {
        mScattering.mv3ScattTopColour  = mScattering.mv3SkyTopColour;
        mScattering.mfScattDrk         = mScattering.mfSkyDrk;
        mScattering.mv3ScattHorColour  = mScattering.mv3SkyHorColour;
        mScattering.mfScattHorPow      = mScattering.mfSkyHorPow;
        mScattering.mv3ScattSunColour  = mScattering.mv3SkySunColour;
        mScattering.mfScattSunPow      = mScattering.mfSkySunPow;
        mScattering.mfScattHorBleedScl = mScattering.mfSkyHorBleedScl;
        mScattering.mfScattHorBleedPow = mScattering.mfSkyHorBleedPow;
        mScattering.mfScattSunBleedPow = mScattering.mfSkySunBleedPow;
    }

    lOutputScattTopColourDrk = Vector4(mScattering.mv3ScattTopColour.X(), mScattering.mv3ScattTopColour.Y(), mScattering.mv3ScattTopColour.Z(), mScattering.mfScattDrk);
    lOutputScattHorColourPow = Vector4(mScattering.mv3ScattHorColour.X(), mScattering.mv3ScattHorColour.Y(), mScattering.mv3ScattHorColour.Z(), mScattering.mfScattHorPow);
    lOutputScattSunColourPow = Vector4(mScattering.mv3ScattSunColour.X(), mScattering.mv3ScattSunColour.Y(), mScattering.mv3ScattSunColour.Z(), mScattering.mfScattSunPow);
    lOutputScattHorBleedSclPow = Vector3(mScattering.mfScattHorBleedScl, mScattering.mfScattHorBleedPow, mScattering.mfScattSunBleedPow);

    const f32 lfInverseScattRange = 1.0f / (mScattering.mafScattDist[1] - mScattering.mafScattDist[0]);
    lOutputScattCoeffs = Vector4(lfInverseScattRange, mScattering.mafScattDist[0] * lfInverseScattRange, mScattering.mfScattPow, mScattering.mfScattCap);

    if (mbOverrideKeyLightDirection)
    {
        lOutputKeyLightDirection         = mOverrideKeyLightDirection;
        lOutputUnbiasedKeyLightDirection = mOverrideKeyLightDirection;
    }
    else
    {
        // ARTIST 0x827D0318..0x827D0388: the upper bound first, then the lower bound, as CalcKeyLightDirection.
        const f32 lfClampedSunAngleRad =
            (rw::math::fpu::Max(rw::math::fpu::Min(mfSunElevTodUBound, mfTimeOfDay), mfSunElevTodLBound)
                - 23400.0f /* 0x820CAA7C */) * 0.000072722054f /* 0x820CAA78 */;

        lOutputUnbiasedKeyLightDirection =
            ComputeKeyLightDirection((mfTimeOfDay - 23400.0f /* 0x820CAA7C */) * 0.000072722054f /* 0x820CAA78 */,
                                     mfSunRigRotation, mfSunTiltAtHorizon, mfSunTiltAtMidday);
        lOutputKeyLightDirection =
            ComputeKeyLightDirection(lfClampedSunAngleRad,
                                     mfSunRigRotation, mfSunTiltAtHorizon, mfSunTiltAtMidday);
    }

    lOutputKeyLightColour         = mLighting.mv3KeyLightColour;
    lOutputKeyLightSpecularColour = mLighting.mv3SpecularColour;

    lOutputCloud0LiteColour = mClouds.mav3LayerLiteColour[0];
    lOutputCloud1LiteColour = mClouds.mav3LayerLiteColour[1];
    lOutputCloud0DarkColour = mClouds.mav3LayerDarkColour[0];
    lOutputCloud1DarkColour = mClouds.mav3LayerDarkColour[1];
    lOutputCloudOpacity     = Vector2(mClouds.mafLayerOpacity[0], mClouds.mafLayerOpacity[1]);
    lOutputCloudDensity     = Vector2(mClouds.mafLayerDensity[0], mClouds.mafLayerDensity[1]);
    lOutputCloudFeathering  = Vector2(mClouds.mafLayerFeathering[0], mClouds.mafLayerFeathering[1]);

    const VecFloat lfCloud0Scale(mClouds.mafLayerScale[0] * 0.000125000006f);   // 0x820CD130
    lOutputCloud0ScaleAndOffset.Set(VecFloat(mCloud0Disp.X()), VecFloat(mCloud0Disp.Y()), lfCloud0Scale, lfCloud0Scale);

    if (mbSetIrradianceFromSky)
    {
        ComputeIrradianceRigFromSky(mLighting.mv3KeyFillColour, mLighting.mv3ShadowFillColour,
                                    mLighting.mv3LeftFillColour, mLighting.mv3RightFillColour,
                                    mLighting.mv3UpFillColour, mLighting.mv3DownFillColour,
                                    lOutputSkyTopColourDrk, lOutputSkyHorColourPow, lOutputSkySunColourPow,
                                    lOutputSkyHorBleedSclPow, lOutputKeyLightDirection);
    }

    mGlobalIrradianceManager.ComputeIrradiance(lOutputKeyLightDirection,
                                               mLighting.mv3KeyFillColour * mLighting.mfAmbientIrradianceScale,
                                               mLighting.mv3ShadowFillColour * mLighting.mfAmbientIrradianceScale,
                                               mLighting.mv3RightFillColour * mLighting.mfAmbientIrradianceScale,
                                               mLighting.mv3LeftFillColour * mLighting.mfAmbientIrradianceScale,
                                               mLighting.mv3UpFillColour * mLighting.mfAmbientIrradianceScale,
                                               mLighting.mv3DownFillColour * mLighting.mfAmbientIrradianceScale);
    lOutputIrradianceMatrixR = mGlobalIrradianceManager.GetIrradianceMatrix(0u);
    lOutputIrradianceMatrixG = mGlobalIrradianceManager.GetIrradianceMatrix(1u);
    lOutputIrradianceMatrixB = mGlobalIrradianceManager.GetIrradianceMatrix(2u);
    lOutputAverageIrradianceColour = mGlobalIrradianceManager.GetAverageIrradianceColour();

    // The white level scales the colours and leaves the packed fourth lane alone.
    const VecFloat lfWhiteLevel(mfWhiteLevel);
    Vector4        lWhiteLevelRGB;
    lWhiteLevelRGB.Set(lfWhiteLevel, lfWhiteLevel, lfWhiteLevel, rw::math::vpu::GetVecFloat_One());

    lOutputSkyTopColourDrk   = lOutputSkyTopColourDrk * lWhiteLevelRGB;
    lOutputSkyHorColourPow   = lOutputSkyHorColourPow * lWhiteLevelRGB;
    lOutputSkySunColourPow   = lOutputSkySunColourPow * lWhiteLevelRGB;
    lOutputScattTopColourDrk = lOutputScattTopColourDrk * lWhiteLevelRGB;
    lOutputScattHorColourPow = lOutputScattHorColourPow * lWhiteLevelRGB;
    lOutputScattSunColourPow = lOutputScattSunColourPow * lWhiteLevelRGB;

    lOutputKeyLightColour         = lOutputKeyLightColour * lfWhiteLevel;
    lOutputKeyLightSpecularColour = lOutputKeyLightSpecularColour * lfWhiteLevel;
    lOutputCloud0LiteColour       = lOutputCloud0LiteColour * lfWhiteLevel;
    lOutputCloud1LiteColour       = lOutputCloud1LiteColour * lfWhiteLevel;
    lOutputCloud0DarkColour       = lOutputCloud0DarkColour * lfWhiteLevel;
    lOutputCloud1DarkColour       = lOutputCloud1DarkColour * lfWhiteLevel;

    lOutputIrradianceMatrixR = Matrix44(lfWhiteLevel * lOutputIrradianceMatrixR.xAxis, lfWhiteLevel * lOutputIrradianceMatrixR.yAxis,
                                        lfWhiteLevel * lOutputIrradianceMatrixR.zAxis, lfWhiteLevel * lOutputIrradianceMatrixR.wAxis);
    lOutputIrradianceMatrixG = Matrix44(lfWhiteLevel * lOutputIrradianceMatrixG.xAxis, lfWhiteLevel * lOutputIrradianceMatrixG.yAxis,
                                        lfWhiteLevel * lOutputIrradianceMatrixG.zAxis, lfWhiteLevel * lOutputIrradianceMatrixG.wAxis);
    lOutputIrradianceMatrixB = Matrix44(lfWhiteLevel * lOutputIrradianceMatrixB.xAxis, lfWhiteLevel * lOutputIrradianceMatrixB.yAxis,
                                        lfWhiteLevel * lOutputIrradianceMatrixB.zAxis, lfWhiteLevel * lOutputIrradianceMatrixB.wAxis);
    lOutputAverageIrradianceColour = lOutputAverageIrradianceColour * lfWhiteLevel;

    lOutputKeyLightSpecularColour = lOutputKeyLightSpecularColour * gfSpecularScale;

    lfOutputWhiteLevel = mfWhiteLevel;
}

// =============================================================================================
// The defaults + key-light + junkyard-override slice.
//
//   Construct                    @ 0x827CA408
//   CalcKeyLightDirection        @ 0x827B0638
//   EnableJunkyardLightingSetup  @ 0x827B0F98
//   DisableJunkyardLightingSetup @ 0x827B10E8
//
// All four FIRE at runtime. Every constant below was dumped out of the ARTIST image -- none
// is guessed. Their
// values are all readable as times of day and degrees, which is a good independent check:
//   default time of day 46800 s = 13:00, junkyard 64800 s = 18:00, the time-of-day bounds
//   28800..61200 s = 08:00..17:00, and the sun-elevation clamp 32400..57600 s = 09:00..16:00.
// =============================================================================================

// @ 0x827CA408. Seed the defaults and register the complete scalar Environment controls.
// Season/keyframe controls remain parked with SetupBlend's dependent dynamic-range
// registration; exposing them before that path is restored permits invalid timeline indices.
void EnvironmentManager::Construct()
{
    // ⭐ CORRECTED 2026-08-16 (envstream). Both of these blocks were hand-rolled against the
    // OLD opaque member model and both were wrong; they are now the two real Construct calls
    // the X360 inlines, whose committed homes already carry the asm attestation.
    //
    // (1) The module event-receiver queue. X360 @0x827CA424-0x827CA440 (r3 == this+8):
    //         stw 0x400, 0x10(r3)   -> miCapacity
    //         stw 0x10,  0x14(r3)   -> miAlignment
    //         stw r3+0x18, 0(r3)    -> mpBuffer  == the embedded 1024-byte buffer
    //         bl  CgsModule::BaseEventReceiverQueue::Clear
    //     == CgsModule::EventReceiverQueue<1024,16>::Construct() exactly. The previous code
    //     wrote 1024/16 at this+0x10/this+0x14, which are the queue's COUNT and START OFFSET,
    //     and never Cleared -- so the queue would have reported 1024 pending events to the
    //     very first Prepare that read it.
    mReceiverQueue.Construct();

    // (2) CgsNumeric::Random. X360 @0x827CA444-0x827CA4C4+ is the standard inlined
    //     Random::Construct (seed, mauIntegerBuffer[0] = 1.0f, seven AddRandomFloatToBuffer
    //     refills, then one index bump) -- byte-identical to the one CgsRandom.h homes.
    //     ⚠ The retired hand-rolled copy carried the seed as 0x1AD0891BC87CD8C9, i.e. THE TWO
    //     32-BIT HALVES THE WRONG WAY ROUND: the asm is
    //         lis r10,0x1AD0 / ori r10,0x891B      -> r10 = 0x1AD0891B
    //         lis r9,-0x3784 / ori r9,0xD8C9       -> r9  = 0xC87CD8C9
    //         insrdi r10, r9, 32, 0                -> r9 goes in the HIGH half
    //     == 0xC87CD8C91AD0891B == CgsNumeric::KU_RANDOM_DEFAULT_SEED. This is the second
    //     sighting of exactly the insrdi mistake CgsRandom.h's KU_RANDOM_MULTIPLIER banner
    //     documents. It also refilled the ring from the NEW seed instead of the old one.
    mRandom.Construct();

    mePrepareStage    = E_PREPARE_START;
    meReleaseStage    = E_RELEASE_DONE;

    meStreamOutStage  = E_STREAMOUT_DONE;
    muStreamOutTarget = 0;
    meStreamInStage   = E_STREAMIN_DONE;
    muStreamInTarget  = 0;

    maiSeasons[0]           = -1;
    maiSeasons[1]           = 0;
    miSeasonCurrentlyPlaying = 0;
    miCurrSeason            = 0;
    mfSeasonBlend           = 0.0f;
    mfSeasonBlendDelta      = KF_DEF_SEASON_BLEND_DELTA;
    maiLocations[0]         = 0;
    maiLocations[1]         = 0;
    miCurrLocation          = 0;
    mfLocationBlend         = 1.0f;
    meBlendMode             = E_BLENDMODE_TIMEOFDAY;

    mfTimeOfDay              = KF_DEF_TIME_OF_DAY;
    mfTimeOfDayDelta         = KF_DEF_TIME_OF_DAY_DELTA;
    mfCloudDelta             = KF_DEF_CLOUD_DELTA;
    mfSunRigRotation         = KF_SUN_RIG_ROTATION;
    mfSunTiltAtHorizon       = KF_SUN_TILT_AT_HORIZON;
    mfSunTiltAtMidday        = KF_SUN_TILT_AT_MIDDAY;
    meSetupSeasonsBlendStage = E_SETUPSEASONSBLEND_DONE;

    mBlendFrame.Construct();

    mScattering.Construct();
    mLighting.Construct();
    mClouds.Construct();

    mbSetScattColsFromSky  = false;
    mbSetIrradianceFromSky = false;

    mfTimeOfDayLowerBound = 28800.0f;   // 0x820CC768 (08:00)
    mfTimeOfDayUpperBound = 61200.0f;   // 0x820CAB98 (17:00)
    mfSunElevTodLBound    = 32400.0f;   // 0x8201C214 (09:00)
    mfSunElevTodUBound    = 57600.0f;   // 0x820CC764 (16:00)

    mbUseDefaultEffects         = false;
    mbJunkyardLightingSetup     = false;
    mbOverrideKeyLightDirection = false;

    mfCloudDistanceCurve = 1.0f;

    mbOverrideSeason        = false;
    miOverrideCurrentSeason = 1;
    miOverrideNextSeason    = 1;
    miOverrideKeyframe      = 1;

    mfWhiteLevel = KF_DEF_WHITE_LEVEL;

    mCloud0Disp = Vector2(0.0f, 0.0f);

    // ARTIST @0x827CA7B0..0x827CA960; register the actual engine values.
    {
        CgsDev::DebugInterface lDebugInterface;
        lDebugInterface.RegisterVariable(&mbOverrideSeason, "Environment", "Override season");
        lDebugInterface.RegisterVariable(&miOverrideNextSeason, "Environment", "Season to use");
        lDebugInterface.RegisterVariable(&miOverrideKeyframe, "Environment", "Keyframe to use");
        lDebugInterface.SetRange(&miOverrideNextSeason, 1, 99);
        lDebugInterface.SetRange(&miOverrideKeyframe, 1, 99);
        lDebugInterface.RegisterVariable(&mfWhiteLevel, "Environment", "HDR white level");
        lDebugInterface.SetRange(&mfWhiteLevel, 0.025f, 1.0f);
        lDebugInterface.SetStep(&mfWhiteLevel, 0.025f);

        lDebugInterface.RegisterVariable(&gfBloomLuminanceScale, "Environment", "Bloom luminance scale");
        lDebugInterface.SetRange(&gfBloomLuminanceScale, 0.0f, 5.0f);
        lDebugInterface.SetStep(&gfBloomLuminanceScale, 0.1f);

        lDebugInterface.RegisterVariable(&gfBloomThresholdScale, "Environment", "Bloom threshold scale");
        lDebugInterface.SetRange(&gfBloomThresholdScale, 0.0f, 5.0f);
        lDebugInterface.SetStep(&gfBloomThresholdScale, 0.1f);

        lDebugInterface.RegisterVariable(&gfSpecularScale, "Environment", "Specular scale");
        lDebugInterface.SetRange(&gfSpecularScale, 0.0f, 5.0f);
        lDebugInterface.SetStep(&gfSpecularScale, 0.1f);

        mrTimeStep = 0.0f;   // 0x827CA950
    }
}

// @ 0x827B0638. The world-space key-light (sun) direction for this frame.
//
// When the junkyard override is active the stored direction is returned verbatim; otherwise
// the time of day is first CLAMPED into the sun-elevation window (09:00..16:00) so the sun
// never sits too low, then mapped to an elevation angle by (t - 23400s) * 2*pi/86400 -- i.e.
// seconds of day measured in radians with zero at 06:30 -- and handed to
// EnvironmentSettings::ComputeKeyLightDirection along with the sun rig's three tuning angles.
Vector3 EnvironmentManager::CalcKeyLightDirection() const
{
    if (mbOverrideKeyLightDirection)
    {
        return mOverrideKeyLightDirection;
    }
    // ARTIST 0x827B0688 clamps against the upper bound first, then the lower bound.
    return ComputeKeyLightDirection(
        (rw::math::fpu::Max(rw::math::fpu::Min(mfSunElevTodUBound, mfTimeOfDay), mfSunElevTodLBound)
            - 23400.0f /* 0x820CAA7C */) * 0.000072722054f /* 0x820CAA78 */,
        mfSunRigRotation, mfSunTiltAtHorizon, mfSunTiltAtMidday);
}

// @ 0x827B0F98. Enter the junkyard's fixed lighting: pin the time of day to 18:00, force the
// key-light direction, and pick the direction from whichever loaded junkyard setup is nearest
// to the camera.
void EnvironmentManager::EnableJunkyardLightingSetup()
{
    CGS_ASSERT_AT(!mbJunkyardLightingSetup, "!mbJunkyardLightingSetup", CGS_ARTIST_FILE, 1828);
    mbJunkyardLightingSetup      = true;
    mfTimeBeforeEnteringJunkyard = mfTimeOfDay;
    mbOverrideKeyLightDirection  = true;

    mfTimeOfDayUpperBound = KF_JUNKYARD_TIME_OF_DAY_SECONDS;
    SetTimeOfDay_Seconds(KF_JUNKYARD_TIME_OF_DAY_SECONDS);

    mOverrideKeyLightDirection = K_DEFAULT_JUNKYARD_KEY_LIGHT_DIRECTION;

    VecFloat lNearestDistance = 100000.0f /* 0x820080E8 */;
    for (u32 luI = 0; luI < muNumJunkyardLightingSetupsLoaded; ++luI)
    {
        VecFloat lDistance = rw::math::vpu::Magnitude(mCurrentCameraPosition - maJunkyardLighting[luI].mJunkyardPosition);
        if (lDistance < lNearestDistance)
        {
            lNearestDistance           = lDistance;
            mOverrideKeyLightDirection = maJunkyardLighting[luI].mKeyLightDirection;
        }
    }
}

// @ 0x827B10E8. Leave the junkyard: restore the saved time of day and the default upper bound,
// and drop both overrides.
void EnvironmentManager::DisableJunkyardLightingSetup()
{
    CGS_ASSERT_AT(mbJunkyardLightingSetup,
        "mbJunkyardLightingSetup", CGS_ARTIST_FILE, 1855 /* ARTIST 0x827B1110 */);

    SetTimeOfDay_Seconds(mfTimeBeforeEnteringJunkyard);
    mfTimeOfDayUpperBound       = 61200.0f;   // 0x820CAB98 (17:00)
    mbJunkyardLightingSetup     = false;
    mbOverrideKeyLightDirection = false;
}

// ============================================================================================
// @ 0x827BE698. Fill the four WORLD-layer effects frames from the environment blend frame,
// once per dispatch pass.
//
// CALLER: WorldModule::GenerateDispatchLists @0x827D1CE8 line 382 (this tree,
// BrnWorldModule.cpp:3836) hands it the world dispatch input's GetEffectsFrame(0..3) --
// four frames because kau8SlotsPerEffectsLayer[KU_EFFECTS_LAYER_WORLD] == 4
// (byte_8203E110 = 01 04 02, DATA_NOTE.md section 1).
//
// SIGNATURE: five GPR arguments in the X360 prologue -- r3 = this, r4..r7 = the four frames.
// Nothing is returned (both exits are a bare `b __restgprlr_19`; Hex-Rays' `__int64 result`
// is r4's dead tail value). No float argument, so no PPC float-slot skew to resolve.
//
// PER SLOT the console runs one of two arms, selected by
//     `if (mbUseDefaultEffects != 0 || mBlendFrame.mapKeyframes[i] == 0)`
// (asm: `lbz r11,0x1170(r3)` / `bne` -> default arm; then `cmplwi r8,0` / `beq` -> default arm).
// X360 0x1170 == mbUseDefaultEffects and X360 0x520/0x530 == mBlendFrame.mapKeyframes/mafWeights --
// the members the committed BrnEnvironmentManager.h already names (the dossier's "keyframe pointers"
// and "weights" ARE the BlendFrame). Those are GUEST offsets: on the x64 host Keyframe*[4] doubles,
// so mBlendFrame sits at 0x528, mafWeights at +0x20 inside it and mbUseDefaultEffects at 0x1190 --
// nothing here (or anywhere in the tree) reaches them by offset, only by name.
//
//   KEYFRAME arm  -- 32 B from kf+0x10 -> frame+0x20 (BloomData), weight -> frame+0x08;
//                    80 B from kf+0x30 -> frame+0x40 (VignetteData), weight -> frame+0x0C;
//                    one word from kf+0x80 -> frame+0x110 (TintData::mpColourCube -- the resolved
//                    ColourCube* the keyframe's bundle import wrote there), weight -> frame+0x18.
//   DEFAULT  arm  -- the SAME three writes, but the Bloom/Vignette values are built fresh on the
//                    stack from the shared post-fx defaults and the two weights are 0.0f
//                    (flt_82001CC0) while the tint weight is 0.25f (flt_82003F40); the colour
//                    cube comes from the manager's own mpDefTintData (+0x1194).
//
// The default arm is BYTE-FOR-BYTE the inlined BrnEffects::BloomData::Construct() +
// BrnEffects::VignetteData::Construct() -- proven by diffing it against
// BrnEffectsFrame::Construct @0x822791E8, which stores the identical constant set in the
// identical member order:
//     BloomData    +0x00 flt_820A3A14 (kfDefLuminance 0.98f)   +0x04 flt_820A3A98 (kfDefThreshold 0.77f)
//                  +0x10 unk_82FFAED0 (kv4DefScale)
//     VignetteData +0x00 flt_820A3A9C (kfDefAngle 0.0f)        +0x04 flt_820A3AA0 (kfDefSharpness 0.33f)
//                  +0x10 unk_82FFAE20 (kv2DefAmount)           +0x20 unk_82FFAEC0 (kv2DefCentre)
//                  +0x30 unk_82FFB220 (kv4DefInnerColour)      +0x40 unk_82FFB1A0 (kv4DefOuterColour)
// so it is written here as those two Construct() calls rather than as re-spelled literals.
// (The 8 padding bytes at BloomData+0x08 and VignetteData+0x08 are NOT written by either arm --
// the console copies them out of the uninitialised stack slot, which is exactly what a
// default-constructed local struct copy does. No behaviour depends on them.)
//
// It does NOT write the six mbUse* bools, and it does not touch DoF / blur / 2d-tint --
// those belong to the base (layer 0) and fx-events (layer 2) producers.
//
// mBlendFrame is written by EnvironmentManager::Update (SetupBlend / PerformBlend); while no
// keyframe is set up every slot takes the "no keyframe" arm -- the console's own "environment
// settings not loaded" behaviour.
// mpDefTintData (+0x1194) is written ONLY by EnvironmentManager::Prepare @0x827D49A8
// (`stw r3, 0x1194(r31)` at 0x827D4C10, the POINTER to the default rw::graphics::postfx::ColourCube
// the ResourcePtr at +0x1174 instances); Construct @0x827CA408 does not touch it.
// ⭐ LIVE 2026-08-16 (group tintdata): Prepare's E_PREPARE_WF_ACQUIRE_DEPENDENCIES arm no longer
// HOLDS that publish -- BrnEffects::TintData::mpColourCube is the DWARF's real pointer now, so the
// console's own line is restored and this arm hands the default cube out. Before Prepare runs (or
// on a build where the acquire fails) it is the zero-initialised BSS of the file-scope static
// gGameModule -- which is also what BrnEffects::TintData::Construct() writes -- so the read stays
// deterministic and the null propagates to a null cube, never to a bogus address.
// ============================================================================================
void EnvironmentManager::GenerateEffects(BrnEffectsFrame* lpEffectsFrameA0, BrnEffectsFrame* lpEffectsFrameA1,
                                         BrnEffectsFrame* lpEffectsFrameB0, BrnEffectsFrame* lpEffectsFrameB1) const
{
    BrnEffectsFrame* lapEffectsFrames[4] = { lpEffectsFrameA0, lpEffectsFrameA1, lpEffectsFrameB0, lpEffectsFrameB1 };

    for (u32 luFrame = 0; luFrame < 4; ++luFrame)
    {
        const Keyframe*  lpKeyframe     = mBlendFrame.mapKeyframes[luFrame];
        f32              lfWeight       = mBlendFrame.mafWeights[luFrame];
        BrnEffectsFrame* lpEffectsFrame = lapEffectsFrames[luFrame];

        if (!mbUseDefaultEffects && lpKeyframe != 0)
        {
            lpEffectsFrame->SetBloomData(lpKeyframe->mBloom, lfWeight);
            lpEffectsFrame->SetVignetteData(lpKeyframe->mVignette, lfWeight);
            lpEffectsFrame->SetTintData(lpKeyframe->mTintData, lfWeight);
        }
        else
        {
            BrnEffects::BloomData    lBloomData;
            BrnEffects::VignetteData lVignetteData;
            lBloomData.Construct();
            lVignetteData.Construct();
            lpEffectsFrame->SetBloomData(lBloomData, 0.0f);
            lpEffectsFrame->SetVignetteData(lVignetteData, 0.0f);
            lpEffectsFrame->SetTintData(mDefTintData, 0.25f);
        }
    }
}

// ==============================================================================================
// STEP 9, TASK 2 -- THE BLEND HALF OF "THE ENVIRONMENT MANAGER GOES LIVE" (group envblend).
//
//   BrnWorld::EnvironmentSettings::EnvironmentManager::Update              @ 0x827D6060
//   BrnWorld::EnvironmentSettings::EnvironmentManager::SetupBlend          @ 0x827D4FE8
//   BrnWorld::EnvironmentSettings::EnvironmentManager::SetupTimeOfDayBlend @ 0x827D35C0
//   BrnWorld::EnvironmentSettings::EnvironmentManager::SetupSeasonsBlend   @ 0x827D37A0
//   + FindKeyframes / FirstKeyframe / LastKeyframe -- the three helpers the X360 compiler
//     INLINED into the two Setup*Blend bodies (DWARF BrnEnvironmentManager.h:228/:233/:238),
//     de-inlined here under their DWARF names.
//
// HOW THE FOUR FIT TOGETHER (all of it read off the disassembly, not the pseudocode):
//
//   Update       stamps the frame camera position, publishes the cloud-driven WIND VELOCITY into
//                the update output's EffectsEnvironmentInterface under the buffer's WRITE LOCK,
//                and then runs SetupBlend -> (if it filled the frame) PerformBlend.
//   SetupBlend   is a state machine over meBlendMode: TIMEOFDAY -> (on failure) SEASONS ->
//                (on failure) back to TIMEOFDAY, at most a couple of laps; PAUSED means "no
//                blend this frame"; the reserved value 3 is the environment TOOL's blend.
//   SetupTimeOfDayBlend advances the time of day and brackets it between two keyframes.
//   SetupSeasonsBlend   cross-fades a season swap while streaming, pinned to the first/last
//                keyframe of the day.
//
// FOUR THINGS THE ASM SAYS THAT THE WAVE NOTE'S SKETCH DID NOT:
//  1. THERE IS NO DAY WRAP. SetupTimeOfDayBlend REFLECTS: on crossing either bound the time is
//     clamped to that bound and mfTimeOfDayDelta is NEGATED (0x827D3618-0x827D3634). The day
//     runs 08:00 -> 17:00 -> 08:00 -> ... and each turnaround is what triggers a season swap
//     (SetupSeasonsBlend's completion arm re-seeds the time to the opposite bound and negates
//     the delta again, 0x827D398C-0x827D39B0).
//  2. SLOTS 2/3 ARE THE SECOND *LOCATION*, NOT THE SECOND SEASON. Both Setup*Blend bodies weight
//     slots 0/1 by (1 - mfLocationBlend) and slots 2/3 by mfLocationBlend, over
//     maiLocations[miCurrLocation] and maiLocations[1 - miCurrLocation]. mfSeasonBlend only
//     appears in SetupSeasonsBlend, where it separates slot0/slot2 (current season) from
//     slot1/slot3 (the other season) -- a 2x2 (location x season) corner set.
//  3. Update DOES NOT ADVANCE THE TIME OF DAY. That lives in SetupTimeOfDayBlend. Update's only
//     time-of-day write is the junkyard pin (mbJunkyardLightingSetup -> 18:00).
//  4. THE FRAME DELTA IS mrTimeStep (+0x11C4), NOT the float argument. SetupBlend forwards
//     Update's f1 to SetupTimeOfDayBlend, which then IGNORES it and reloads mrTimeStep
//     (0x827D3600 `lfs f12, 0x11C4(r30)`). WorldModule::Update stages mrTimeStep from the
//     world input's sim TimerStatus -- see the BrnWorldModule.cpp edit this group ships.
// ==============================================================================================

// BrnEnvironmentManager.cpp:1780
void EnvironmentManager::FindKeyframes( const Keyframe*& lpKeyframe0, f32& lfWeight0,
                                        const Keyframe*& lpKeyframe1, f32& lfWeight1,
                                        const TimeLine::LocationData& lLocation, f32 lfTime )
{
    u32 luKeyframe0, luKeyframe1;
    FindKeyframeInds( &luKeyframe0, &lfWeight0, &luKeyframe1, &lfWeight1,
                      lLocation.mpfKeyframeTimes, lLocation.muKeyframeCnt, lfTime );

    lpKeyframe0 = lLocation.mppKeyframes[ luKeyframe0 ];
    lpKeyframe1 = lLocation.mppKeyframes[ luKeyframe1 ];
}

// BrnEnvironmentManager.cpp:1804
void EnvironmentManager::FirstKeyframe( const Keyframe*& lpKeyframe, const TimeLine::LocationData& lLocation )
{
    lpKeyframe = lLocation.mppKeyframes[ 0 ];
}

// BrnEnvironmentManager.cpp:1820
void EnvironmentManager::LastKeyframe( const Keyframe*& lpKeyframe, const TimeLine::LocationData& lLocation )
{
    lpKeyframe = lLocation.mppKeyframes[ lLocation.muKeyframeCnt - 1 ];
}

// =============================================================================================
// @ 0x827D6060. The per-frame environment tick.
//
// SIGNATURE (DWARF :103 `void Update(float32_t, UpdateOutputBuffer*, Vector3)`, confirmed
// against the X360 prologue): r3 = this, f1 = the float (its GPR slot r4 is RESERVED AND
// SKIPPED -- the PPC float-arg rule), r5 = UpdateOutputBuffer*, v1 = the Vector3. The committed
// header already spells the float `lfPlayerSpeed`, which is what WorldModule::Update passes
// (mfLocalPlayerActiveRaceCarSpeed); this body only forwards it to SetupBlend, and every
// downstream reader ignores it. Kept as-is.
//
// STORE-FOR-STORE:
//   0x827D608C  lpOutput->LockForWrite()
//   0x827D6098  stvx128 v127, r31, 0x1C50      mCurrentCameraPosition = lCameraPosition
//   0x827D609C  r3 = lpOutput->GetEffectsEnvironmentInterface()      (the WRITE accessor)
//   0x827D60A0  if (meBlendMode == 2 /*E_BLENDMODE_PAUSED*/) -> publish a ZERO wind velocity
//               else -> the cloud block below, then the junkyard time-of-day pin
//   0x827D63A0  lpOutput->UnlockForWrite()
//   0x827D63B8  if (SetupBlend(mBlendFrame, lfPlayerSpeed, lpOutput)) PerformBlend(mBlendFrame)
//
// THE CLOUD BLOCK (0x827D60AC-0x827D6354) is one long VMX stanza that Hex-Rays cannot render.
// Decoded from the disassembly it is:
//     angle   = mClouds.mfDirectionAngle * (pi/180)                 [flt_820CA158 = 0.0174533]
//     x       = angle - 2*pi * round(angle / (2*pi))                [unk_82000C60 lanes 1 and 3
//                                                                    = 6.28319 and 0.159155]
//     s = sin(x), c = cos(x)  -- evaluated as the two 12-term odd/even Taylor polynomials whose
//     coefficient vectors are unk_82000BD0/BE0/BF0 (1, -1/6, 1/120, -1/5040, 1/9!, ... : SIN)
//     and unk_82000C00/C10/C20 (1, -1/2, 1/24, -1/720, 1/8!, ... : COS). This is the inlined
//     XMScalarSinCos range-reduce + polynomial, so it is written back as cosf/sinf.
//     `vperm v0, v0(cos), v3(sin), unk_82CDA350` with control 00010203 14151617 00010203
//     00010203 packs them as (c, s, c, c) -- so lanes z and w carry the COSINE, reproduced.
//     step    = (c,s,c,c) * mClouds.mafLayerSpeed[0] * mfCloudDelta * mrTimeStep
//     mCloud0Disp += step                                          [lvx/vaddfp/stvx at +0x11B0]
//     wind     = step * (1/3)                                      [vrefp + 2 Newton-Raphson
//                                                                   refinements of flt_820CA5B0[0]
//                                                                   = 3.0, then vmulfp]
//     if (mbJunkyardLightingSetup) mfTimeOfDay = 64800 s (18:00)   [flt_82F307F0]
// The junkyard pin is INSIDE the non-paused arm only (0x827D6358 sits after the VMX block and
// the paused arm branches straight past it to the unlock).
//
// PC NOTE: nothing else in this build writes mCloud0Disp, and the sky/cloud shader that consumes
// it is not wired yet, so the accumulator is currently write-only -- the observable half of this
// arm is the wind velocity, which the effects module reads. Stated, not worked around.
// =============================================================================================
void EnvironmentManager::Update( f32 lfPlayerCarSpeed, BrnWorldIO::UpdateOutputBuffer* lpOutput,
                                 Vector3 lCurrentCameraPosition )
{
    lpOutput->LockForWrite();
    mCurrentCameraPosition = lCurrentCameraPosition;
    BrnEffects::EffectsEnvironmentInterface& lEffectsInterface = *lpOutput->GetEffectsEnvironmentInterface();

    if ( meBlendMode != E_BLENDMODE_PAUSED )
    {
        VecFloat lvfSinDirection;
        VecFloat lvfCosDirection;
        rw::math::vpu::SinCos( mClouds.GetDirectionAngle() * KF_DEGREES_TO_RADIANS, lvfSinDirection, lvfCosDirection );

        Vector2 lCloud0Delta = Vector2( lvfCosDirection, lvfSinDirection ) * mClouds.GetLayerSpeed( 0 ) * mfCloudDelta * mrTimeStep;
        mCloud0Disp += lCloud0Delta;

        Vector2 lvCloudVelocity = lCloud0Delta / KF_CLOUD_WIND_DIVISOR;
        lEffectsInterface.SetWindVelocity( lvCloudVelocity );

        if ( mbJunkyardLightingSetup )
        {
            SetTimeOfDay_Seconds( KF_JUNKYARD_TIME_OF_DAY_SECONDS );
        }
    }
    else
    {
        lEffectsInterface.SetWindVelocity( Vector2( 0.0f, 0.0f ) );
    }

    lpOutput->UnlockForWrite();

    if ( SetupBlend( mBlendFrame, lfPlayerCarSpeed, lpOutput ) )
    {
        PerformBlend( mBlendFrame );
    }
}

// =============================================================================================
// @ 0x827D4FE8. The blend-mode state machine.
//
// SIGNATURE (DWARF :197 `bool SetupBlend(BlendFrame&, float32_t, UpdateOutputBuffer*)`): the
// caller loads r3=this, r4=&mBlendFrame, f1=the float, r6=lpOutput (0x827D63A4-0x827D63B8) --
// r5 is RESERVED AND SKIPPED for the float, which is why the float is the SECOND parameter and
// the buffer the third. Hex-Rays' 4-GPR prototype is wrong.
//
// switch (meBlendMode) -- a 4-entry jump table at 0x827D5070 with everything > 3 falling into
// the retry counter:
//   0 E_BLENDMODE_TIMEOFDAY : the debug season/keyframe override arm (mbOverrideSeason), then
//                             SetupTimeOfDayBlend; on success return true. On failure rewind
//                             meSetupSeasonsBlendStage to START, set meBlendMode = SEASONS and
//                             FALL THROUGH (the console does not re-read the switch).
//   1 E_BLENDMODE_SEASONS   : SetupSeasonsBlend; on success return true, else meBlendMode =
//                             TIMEOFDAY and go round again.
//   2 E_BLENDMODE_PAUSED    : return false (Update then skips PerformBlend).
//   3 (reserved, TOOL)      : SetupUpdateFromToolBlend, return true. NOTE: this value is NOT in
//                             the DecFIGS EBlendMode enum (which stops at PAUSED = 2); it is
//                             the X360's reserved blocking value, and the committed
//                             UpdateFromTool @0x827B0DA8 already writes it. Named
//                             KI_BLENDMODE_TOOL rather than invented as an enumerator.
// The loop is UNBOUNDED on the console: the retry counter only fires an assert once it has gone
// round twice (`cmplwi r16,2 / addi r16,r16,1 / blt`, compare BEFORE the increment) and then
// branches back into the switch anyway (0x827D5268 `b loc_827D504C`). Reproduced exactly.
// =============================================================================================
bool EnvironmentManager::SetupBlend( BlendFrame& lRes, f32 lfCarSpeed,
                                     BrnWorldIO::UpdateOutputBuffer* lpOutput )
{
    u32 luNumIts = 0;

    for ( ;; )
    {
        switch ( meBlendMode )
        {
        case E_BLENDMODE_TIMEOFDAY:
            if ( mbOverrideSeason )
            {
                const TimeLine* lpTimeLine = ResourcePointerAssertThingy( maSeasonPtrs[ miCurrSeason ] );
                s32 liLocation = maiLocations[ miCurrLocation ];
                const TimeLine::LocationData& lLocation = lpTimeLine->mpLocationDatii[ liLocation ];

                CgsDev::DebugInterface lDebugInterface;
                lDebugInterface.SetRange( &miOverrideKeyframe, 1, static_cast<s32>( lLocation.muKeyframeCnt ) );

                mfTimeOfDay = lLocation.mpfKeyframeTimes[ miOverrideKeyframe - 1 ];

                if ( miOverrideCurrentSeason == miOverrideNextSeason )
                {
                    if ( SetupTimeOfDayBlend( lRes, lpOutput, lfCarSpeed ) )
                    {
                        return true;
                    }
                }
                else
                {
                    CGS_ASSERT_AT( miOverrideNextSeason > 0, "miOverrideNextSeason > 0", CGS_ARTIST_FILE, 1420 );
                    CGS_ASSERT_AT( miOverrideNextSeason <= static_cast<s32>( mDictionaryPtr.GetMemoryResource()->muSeasonCnt ),
                                   "miOverrideNextSeason <= (int32_t)((const Dictionary*)mDictionaryPtr.GetMemoryResource())->muSeasonCnt",
                                   CGS_ARTIST_FILE, 1421 );
                    miOverrideCurrentSeason = miOverrideNextSeason;
                }
            }
            else if ( SetupTimeOfDayBlend( lRes, lpOutput, lfCarSpeed ) )
            {
                return true;
            }

            meSetupSeasonsBlendStage = E_SETUPSEASONSBLEND_START;
            meBlendMode              = E_BLENDMODE_SEASONS;
            // fall through

        case E_BLENDMODE_SEASONS:
            if ( SetupSeasonsBlend( lRes, lpOutput ) )
            {
                return true;
            }
            meBlendMode = E_BLENDMODE_TIMEOFDAY;
            break;

        case E_BLENDMODE_PAUSED:
            return false;

        case KI_BLENDMODE_TOOL:
            SetupUpdateFromToolBlend( lRes, lpOutput );
            return true;
        }

        CGS_ASSERT_STREAM_AT( luNumIts++ < 2, "Incorrect time keys fed to the environment manager", CGS_ARTIST_FILE, 1455 );
    }
}

// =============================================================================================
// @ 0x827D35C0. Advance the time of day, then bracket it.
//
// SIGNATURE (DWARF :207 `bool SetupTimeOfDayBlend(BlendFrame&, UpdateOutputBuffer*, float32_t)`):
// the call site loads r3=this, r4=&mBlendFrame, r5=lpOutput, f1=the float (0x827D510C-0x827D511C)
// -- three GPRs then the FPR, so the float is the THIRD parameter. The body NEVER READS IT
// (0x827D366C overwrites f1 from mfTimeOfDay before the first use); the frame delta it actually
// scales by is mrTimeStep. Kept in the signature because the console passes it.
//
// STORE-FOR-STORE:
//   0x827D35DC  if (StreamOut(lpOutput)) StreamIn(lpOutput);
//   0x827D3604  tod' = mfTimeOfDayDelta * mrTimeStep + mfTimeOfDay;  mfTimeOfDay = tod'
//   0x827D3610  if (tod' <  mfTimeOfDayLowerBound) { mfTimeOfDay = lower; delta = -delta; }
//   0x827D3624  else if (tod' > mfTimeOfDayUpperBound) { mfTimeOfDay = upper; delta = -delta; }
//               -- note BOTH clamps share the single `fneg` at 0x827D3630, and the negation
//                  uses the ORIGINAL delta (f13, loaded at 0x827D35FC).
//   0x827D3638  re-read mfTimeOfDay; if (lower > tod || tod > upper) return false
//   0x827D3650  lpTimeLine = maSeasonPtrs[miCurrSeason].GetMemoryResource()
//   0x827D3690  locA = maiLocations[miCurrLocation], locB = maiLocations[1 - miCurrLocation]
//               (the asm forms the two indices as (miCurrLocation + 314)*4 and
//                (315 - miCurrLocation)*4 off `this` -- i.e. the 2-entry array at +0x4E8)
//   0x827D36C4  FindKeyframes(...slots 0/1..., lpTimeLine->mpLocationDatii[locA], mfTimeOfDay)
//   0x827D370C  FindKeyframes(...slots 2/3..., lpTimeLine->mpLocationDatii[locB], mfTimeOfDay)
//   0x827D374C  w0 *= (1 - mfLocationBlend); w1 *= (1 - mfLocationBlend);
//               w2 *= mfLocationBlend;       w3 *= mfLocationBlend;      return true
//
// GUEST-STRIDE WARNING (rule 1): the console reaches LocationData as `mpLocationDatii + 12*i`
// -- 12 is the GUEST sizeof(LocationData) (u32 + 2 x 4-byte pointers). On x64 it is 24 with
// padding, so the index MUST go through the typed array, which is what the line below does.
// Nothing here reaches a member by offset.
// =============================================================================================
bool EnvironmentManager::SetupTimeOfDayBlend( BlendFrame& lBlendFrame,
                                              BrnWorldIO::UpdateOutputBuffer* lpOutput,
                                              f32 lfCarSpeed )
{
    if ( StreamOut( lpOutput ) )
    {
        StreamIn( lpOutput );
    }

    mfTimeOfDay += mfTimeOfDayDelta * mrTimeStep;

    if ( mfTimeOfDay < mfTimeOfDayLowerBound )
    {
        mfTimeOfDay      = mfTimeOfDayLowerBound;
        mfTimeOfDayDelta = -mfTimeOfDayDelta;
    }
    else if ( mfTimeOfDay > mfTimeOfDayUpperBound )
    {
        mfTimeOfDay      = mfTimeOfDayUpperBound;
        mfTimeOfDayDelta = -mfTimeOfDayDelta;
    }

    if ( mfTimeOfDayLowerBound <= mfTimeOfDay && mfTimeOfDay <= mfTimeOfDayUpperBound )
    {
        const TimeLine* lpTimeLine = ResourcePointerAssertThingy( maSeasonPtrs[ miCurrSeason ] );

        s32 liLocationA = maiLocations[ miCurrLocation ], liLocationB = maiLocations[ 1 - miCurrLocation ];

        const TimeLine::LocationData& lLocationA = lpTimeLine->mpLocationDatii[ liLocationA ];
        const TimeLine::LocationData& lLocationB = lpTimeLine->mpLocationDatii[ liLocationB ];

        FindKeyframes( lBlendFrame.mapKeyframes[ 0 ], lBlendFrame.mafWeights[ 0 ],
                       lBlendFrame.mapKeyframes[ 1 ], lBlendFrame.mafWeights[ 1 ],
                       lLocationA, mfTimeOfDay );
        FindKeyframes( lBlendFrame.mapKeyframes[ 2 ], lBlendFrame.mafWeights[ 2 ],
                       lBlendFrame.mapKeyframes[ 3 ], lBlendFrame.mafWeights[ 3 ],
                       lLocationB, mfTimeOfDay );

        lBlendFrame.mafWeights[ 0 ] *= 1.0f - mfLocationBlend;
        lBlendFrame.mafWeights[ 1 ] *= 1.0f - mfLocationBlend;
        lBlendFrame.mafWeights[ 2 ] *= mfLocationBlend;
        lBlendFrame.mafWeights[ 3 ] *= mfLocationBlend;

        return true;
    }

    return false;
}

// =============================================================================================
// @ 0x827D37A0. The season-swap stage machine + the 2x2 (location x season) corner blend.
//
// SIGNATURE (DWARF :212 `bool SetupSeasonsBlend(BlendFrame&, UpdateOutputBuffer*)`): three GPRs,
// no float (0x827D51E8-0x827D51F4).
//
// The CURRENT season's timeline is fetched BEFORE the switch (0x827D37C0-0x827D37D0) and the
// "other" timeline starts out aliased to it (`mr r29, r28` at 0x827D37E8) -- which is what the
// still-streaming stages and the default arm fall through with.
//
// switch (meSetupSeasonsBlendStage) -- a 5-entry table at 0x827D3810:
//   0 START        : mfSeasonBlend = 0; fall through
//   1 WF_STREAMOUT : stage = 1; if (!StreamOut(lpOutput)) -> the blend tail; else fall through
//   2 WF_STREAMIN  : stage = 2; if (!StreamIn(lpOutput))  -> the blend tail; else fall through
//   3 BLEND        : stage = 3; mfSeasonBlend += (mbOverrideSeason ? 1.0 : mfSeasonBlendDelta)
//                    if (mfSeasonBlend > 1.0):
//                        DiscardCurrSeason(); miCurrSeason = 1 - miCurrSeason;
//                        if (!mbOverrideSeason)
//                            mfTimeOfDay = (mfTimeOfDayDelta > 0) ? upper bound : lower bound;
//                        mfTimeOfDayDelta = -mfTimeOfDayDelta;
//                        stage = DONE; return false;      <-- the ONLY false exit
//                    else the "other" timeline = maSeasonPtrs[1 - miCurrSeason] -> the tail
//                    (asm 0x827D389C: `r11 = miCurrSeason<<5; r11 = this - r11; r3 = r11 + 0x4B0`
//                     == &maSeasonPtrs[1 - miCurrSeason] for miCurrSeason in {0,1})
//   4 DONE         : stage = DONE; return false
//   default        : the blend tail
//
// THE TAIL (0x827D38B4): four corners of (location A/B) x (current/other season), each pinned to
// the FIRST keyframe of the day when time is running BACKWARDS (mfTimeOfDayDelta <= 0) and the
// LAST when it is running forwards, with the separable weights
//   w0 = (1-loc)*(1-season)   w1 = (1-loc)*season   w2 = (1-season)*loc   w3 = season*loc
// (0x827D39FC-0x827D3A4C, in that expression order).
// =============================================================================================
bool EnvironmentManager::SetupSeasonsBlend( BlendFrame& lBlendFrame,
                                            BrnWorldIO::UpdateOutputBuffer* lpOutput )
{
    const TimeLine* lpTimeLine0 = ResourcePointerAssertThingy( maSeasonPtrs[ miCurrSeason ] );
    const TimeLine* lpTimeLine1 = lpTimeLine0;

    switch ( meSetupSeasonsBlendStage )
    {
    case E_SETUPSEASONSBLEND_START:
        mfSeasonBlend = 0.0f;
        // fall through

    case E_SETUPSEASONSBLEND_WF_STREAMOUT:
        meSetupSeasonsBlendStage = E_SETUPSEASONSBLEND_WF_STREAMOUT;
        if ( !StreamOut( lpOutput ) )
        {
            break;
        }
        // fall through

    case E_SETUPSEASONSBLEND_WF_STREAMIN:
        meSetupSeasonsBlendStage = E_SETUPSEASONSBLEND_WF_STREAMIN;
        if ( !StreamIn( lpOutput ) )
        {
            break;
        }
        // fall through

    case E_SETUPSEASONSBLEND_BLEND:
        meSetupSeasonsBlendStage = E_SETUPSEASONSBLEND_BLEND;
        if ( mbOverrideSeason )
        {
            mfSeasonBlend += 1.0f;
        }
        else
        {
            mfSeasonBlend += mfSeasonBlendDelta;
        }

        if ( mfSeasonBlend <= 1.0f )
        {
            lpTimeLine1 = ResourcePointerAssertThingy( maSeasonPtrs[ 1 - miCurrSeason ] );
            break;
        }

        DiscardCurrSeason();
        miCurrSeason = 1 - miCurrSeason;

        if ( !mbOverrideSeason )
        {
            // A new season starts where the old one's day ended.
            if ( mfTimeOfDayDelta > 0.0f )
            {
                mfTimeOfDay = mfTimeOfDayUpperBound;
            }
            else
            {
                mfTimeOfDay = mfTimeOfDayLowerBound;
            }
        }
        mfTimeOfDayDelta = -mfTimeOfDayDelta;
        // fall through

    case E_SETUPSEASONSBLEND_DONE:
        meSetupSeasonsBlendStage = E_SETUPSEASONSBLEND_DONE;
        return false;
    }

    s32 liLocationA = maiLocations[ miCurrLocation ], liLocationB = maiLocations[ 1 - miCurrLocation ];

    const TimeLine::LocationData& lLocationA0 = lpTimeLine0->mpLocationDatii[ liLocationA ];
    const TimeLine::LocationData& lLocationB0 = lpTimeLine0->mpLocationDatii[ liLocationB ];
    const TimeLine::LocationData& lLocationA1 = lpTimeLine1->mpLocationDatii[ liLocationA ];
    const TimeLine::LocationData& lLocationB1 = lpTimeLine1->mpLocationDatii[ liLocationB ];

    if ( mfTimeOfDayDelta > 0.0f )
    {
        LastKeyframe( lBlendFrame.mapKeyframes[ 0 ], lLocationA0 );
        LastKeyframe( lBlendFrame.mapKeyframes[ 1 ], lLocationA1 );
        LastKeyframe( lBlendFrame.mapKeyframes[ 2 ], lLocationB0 );
        LastKeyframe( lBlendFrame.mapKeyframes[ 3 ], lLocationB1 );
    }
    else
    {
        FirstKeyframe( lBlendFrame.mapKeyframes[ 0 ], lLocationA0 );
        FirstKeyframe( lBlendFrame.mapKeyframes[ 1 ], lLocationA1 );
        FirstKeyframe( lBlendFrame.mapKeyframes[ 2 ], lLocationB0 );
        FirstKeyframe( lBlendFrame.mapKeyframes[ 3 ], lLocationB1 );
    }

    lBlendFrame.mafWeights[ 0 ] = ( 1.0f - mfLocationBlend ) * ( 1.0f - mfSeasonBlend );
    lBlendFrame.mafWeights[ 1 ] = ( 1.0f - mfLocationBlend ) * mfSeasonBlend;
    lBlendFrame.mafWeights[ 2 ] = ( 1.0f - mfSeasonBlend ) * mfLocationBlend;
    lBlendFrame.mafWeights[ 3 ] = mfSeasonBlend * mfLocationBlend;

    return true;
}

// =============================================================================================
// The environment manager's STREAMING half.
//
//   Prepare                    @ 0x827D49A8   (JSON)
//   StreamIn                   @ 0x827D31E8   (JSON)
//   StreamOut                  @ 0x827D2EB0   (HOLES_DUMP.md -- no JSON, dumped by the conductor)
//   RequestNextSeason          @ 0x827C4EA0   (HOLES_DUMP.md)
//   ReadJunkyardLightingData   @ 0x827BEBD8   (JSON)
//
// Prepare, StreamIn and StreamOut advance through consecutive stages in the same call
// until an asynchronous reply is pending. RequestNextSeason and the lighting parser
// remain separate existing owners. Queue response tags are 2 (load), 3 (unload),
// and 4 (acquire), as in the ARTIST request and receiver paths.
// =============================================================================================

namespace
{
    // The X360 artist override file RequestNextSeason reads (0x820CC2C0).
    const char* const KAC_SEASON_OVERRIDE_FILE = "d:\\Season.txt";

    // The two resource pools the environment assets live in (the `li r6` of each request).
    const s32 KI_POOL_POSTFX      = 10;
    const s32 KI_POOL_ENVIRONMENT = 16;

    // The event ids the resource module posts back on the receiver queue.
    const s32 KI_EVENT_LOAD_BUNDLE_RESPONSE      = 2;
    const s32 KI_EVENT_UNLOAD_BUNDLE_RESPONSE    = 3;
    const s32 KI_EVENT_ACQUIRE_RESOURCE_RESPONSE = 4;
}




// ARTIST827D2EB0: unload the current season and its optional colour cubes.
bool EnvironmentManager::StreamOut(BrnWorldIO::UpdateOutputBuffer* lpOutput)
{
    const CgsModule::Event* lpEvent;
    s32                     liEventSize;

    switch (meStreamOutStage)
    {
    case E_STREAMOUT_START:
    case E_STREAMOUT_DISCARD_SEASON:
        meStreamOutStage = E_STREAMOUT_DISCARD_SEASON;
        maSeasonPtrs[muStreamOutTarget] = CgsResource::ResourcePtr<TimeLine>();
        // fall through

    case E_STREAMOUT_UNLOAD_SEASON:
        meStreamOutStage = E_STREAMOUT_UNLOAD_SEASON;
        lpOutput->LockForWrite();
        miResourceCnt = 0;
        {
            const Dictionary* lpDictionary = mDictionaryPtr.GetMemoryResource();
            s32 liTgtSeasonIdx = maiSeasons[muStreamOutTarget];
            const Dictionary::SeasonData& lTgtSeasonData = lpDictionary->mpSeasonDatii[liTgtSeasonIdx];

            lpOutput->GetResourceRequestResourceInterface()->UnloadBundle(&mReceiverQueue, miResourceCnt++, KI_POOL_ENVIRONMENT, lTgtSeasonData.macBundle);
        }
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
        // fall through

    case E_STREAMOUT_WF_UNLOAD_SEASON:
        meStreamOutStage = E_STREAMOUT_WF_UNLOAD_SEASON;
        if (mReceiverQueue.GetCount() < miResourceCnt)
        {
            break;
        }
        if (miResourceCnt > 0)
        {
            CGS_ASSERT_STREAM_AT(mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize) == KI_EVENT_UNLOAD_BUNDLE_RESPONSE,
                                 "Invalid event id received\n", CGS_ARTIST_FILE, 1025);
        }
        // fall through

    case E_STREAMOUT_UNLOAD_SEASON_COLOURCUBES:
        meStreamOutStage = E_STREAMOUT_UNLOAD_SEASON_COLOURCUBES;
        lpOutput->LockForWrite();
        miResourceCnt = 0;
        {
            const Dictionary* lpDictionary = mDictionaryPtr.GetMemoryResource();
            s32 liTgtSeasonIdx = maiSeasons[muStreamOutTarget];
            const Dictionary::SeasonData& lTgtSeasonData = lpDictionary->mpSeasonDatii[liTgtSeasonIdx];

            if (strlen(lTgtSeasonData.macColourCubesBundle) > 0)
            {
                lpOutput->GetResourceRequestResourceInterface()->UnloadBundle(&mReceiverQueue, miResourceCnt++, KI_POOL_ENVIRONMENT, lTgtSeasonData.macColourCubesBundle);
            }
        }
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
        // fall through

    case E_STREAMOUT_WF_UNLOAD_SEASON_COLOURCUBES:
        meStreamOutStage = E_STREAMOUT_WF_UNLOAD_SEASON_COLOURCUBES;
        if (mReceiverQueue.GetCount() < miResourceCnt)
        {
            break;
        }
        if (miResourceCnt > 0)
        {
            CGS_ASSERT_STREAM_AT(mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize) == KI_EVENT_UNLOAD_BUNDLE_RESPONSE,
                                 "Invalid event id received\n", CGS_ARTIST_FILE, 1074);
        }
        // fall through

    case E_STREAMOUT_REQUEST_NEXT_SEASON:
        meStreamOutStage = E_STREAMOUT_REQUEST_NEXT_SEASON;
        RequestNextSeason();
        // fall through

    case E_STREAMOUT_DONE:
        meStreamOutStage = E_STREAMOUT_DONE;
        return true;
    }

    return false;
}

// ARTIST827D31E8: load colour cubes and the season bundle, then bind its timeline.
bool EnvironmentManager::StreamIn(BrnWorldIO::UpdateOutputBuffer* lpOutput)
{
    const CgsModule::Event* lpEvent;
    s32                     liEventId;
    s32                     liEventSize;

    switch (meStreamInStage)
    {
    case E_STREAMIN_START:
    case E_STREAMIN_LOAD_SEASON_COLOURCUBES:
        meStreamInStage = E_STREAMIN_LOAD_SEASON_COLOURCUBES;
        lpOutput->LockForWrite();
        miResourceCnt = 0;
        {
            const Dictionary* lpDictionary = mDictionaryPtr.GetMemoryResource();
            s32 liTgtSeasonIdx = maiSeasons[muStreamInTarget];
            const Dictionary::SeasonData& lTgtSeasonData = lpDictionary->mpSeasonDatii[liTgtSeasonIdx];

            if (strlen(lTgtSeasonData.macColourCubesBundle) > 0)
            {
                lpOutput->GetResourceRequestResourceInterface()->LoadBundle(&mReceiverQueue, miResourceCnt++, KI_POOL_ENVIRONMENT, lTgtSeasonData.macColourCubesBundle, false);
            }
        }
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
        // fall through

    case E_STREAMIN_WF_LOAD_SEASON_COLOURCUBES:
        meStreamInStage = E_STREAMIN_WF_LOAD_SEASON_COLOURCUBES;
        if (mReceiverQueue.GetCount() < miResourceCnt)
        {
            break;
        }
        if (miResourceCnt > 0)
        {
            liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            CGS_ASSERT_STREAM_AT(liEventId == KI_EVENT_LOAD_BUNDLE_RESPONSE, "Invalid event id received\n", CGS_ARTIST_FILE, 1165);
        }
        // fall through

    case E_STREAMIN_LOAD_SEASON:
        meStreamInStage = E_STREAMIN_LOAD_SEASON;
        lpOutput->LockForWrite();
        miResourceCnt = 0;
        {
            const Dictionary* lpDictionary = mDictionaryPtr.GetMemoryResource();
            s32 liTgtSeasonIdx = maiSeasons[muStreamInTarget];
            const Dictionary::SeasonData& lTgtSeasonData = lpDictionary->mpSeasonDatii[liTgtSeasonIdx];

            lpOutput->GetResourceRequestResourceInterface()->LoadBundle(&mReceiverQueue, miResourceCnt++, KI_POOL_ENVIRONMENT, lTgtSeasonData.macBundle, false);
        }
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
        // fall through

    case E_STREAMIN_WF_LOAD_SEASON:
        meStreamInStage = E_STREAMIN_WF_LOAD_SEASON;
        if (mReceiverQueue.GetCount() < miResourceCnt)
        {
            break;
        }
        if (miResourceCnt > 0)
        {
            liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            CGS_ASSERT_STREAM_AT(liEventId == KI_EVENT_LOAD_BUNDLE_RESPONSE, "Invalid event id received\n", CGS_ARTIST_FILE, 1211);
        }
        // fall through

    case E_STREAMIN_ACQUIRE_SEASON:
        meStreamInStage = E_STREAMIN_ACQUIRE_SEASON;
        lpOutput->LockForWrite();
        miResourceCnt = 0;
        {
            const Dictionary* lpDictionary = mDictionaryPtr.GetMemoryResource();
            s32 liSeasonIdx = maiSeasons[muStreamInTarget];
            const Dictionary::SeasonData& lSeasonData = lpDictionary->mpSeasonDatii[liSeasonIdx];

            lpOutput->GetResourceRequestResourceInterface()->AcquireResource(&mReceiverQueue, miResourceCnt++, KI_POOL_ENVIRONMENT, lSeasonData.macResourceName);
        }
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
        // fall through

    case E_STREAMIN_WF_ACQUIRE_SEASON:
        meStreamInStage = E_STREAMIN_WF_ACQUIRE_SEASON;
        if (mReceiverQueue.GetCount() < miResourceCnt)
        {
            break;
        }
        {
            liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            CGS_ASSERT_STREAM_AT(liEventId == KI_EVENT_ACQUIRE_RESOURCE_RESPONSE, "Invalid event id received\n", CGS_ARTIST_FILE, 1254);

            const CgsResource::Events::AcquireResourceResponse* lpAquireResourceResponse =
                reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);
            maSeasonPtrs[muStreamInTarget] = lpAquireResourceResponse->GetHandle();
        }
        // fall through

    case E_STREAMIN_DONE:
        meStreamInStage = E_STREAMIN_DONE;
        return true;
    }

    return false;
}

// ARTIST827D49A8: original asynchronous dependency and junkyard file state machine.
bool EnvironmentManager::Prepare(BrnWorldIO::UpdateOutputBuffer* lpOutput)
{
    const CgsModule::Event* lpEvent;
    s32                     liEventId;
    s32                     liEventSize;

    switch (mePrepareStage)
    {
    case E_PREPARE_START:
    case E_PREPARE_LOAD_DEPENDENCIES:
        mePrepareStage = E_PREPARE_LOAD_DEPENDENCIES;
        mbJunkyardLightingSetup     = false;
        mbOverrideKeyLightDirection = false;

        lpOutput->LockForWrite();
        miResourceCnt = 0;
        lpOutput->GetResourceRequestResourceInterface()->LoadBundle(&mReceiverQueue, miResourceCnt++, KI_POOL_POSTFX, "PostFx/colourcubedictionary.bin", false);
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
        // fall through

    case E_PREPARE_WF_LOAD_DEPENDENCIES:
        mePrepareStage = E_PREPARE_WF_LOAD_DEPENDENCIES;
        if (mReceiverQueue.GetCount() < miResourceCnt)
        {
            break;
        }
        liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
        CGS_ASSERT_STREAM_AT(liEventId == KI_EVENT_LOAD_BUNDLE_RESPONSE, "Invalid event id received\n", CGS_ARTIST_FILE, 253);
        // fall through

    case E_PREPARE_ACQUIRE_DEPENDENCIES:
        mePrepareStage = E_PREPARE_ACQUIRE_DEPENDENCIES;
        lpOutput->LockForWrite();
        miResourceCnt = 0;
        lpOutput->GetResourceRequestResourceInterface()->AcquireResource(&mReceiverQueue, miResourceCnt++, KI_POOL_POSTFX,
            "gamedb://burnout5/Playground/PostFx/ColourCubeDictionary/rgb_colourcube.tga.ImageFile?ID=217407");
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
        // fall through

    case E_PREPARE_WF_ACQUIRE_DEPENDENCIES:
        mePrepareStage = E_PREPARE_WF_ACQUIRE_DEPENDENCIES;
        if (mReceiverQueue.GetCount() < miResourceCnt)
        {
            break;
        }
        {
            liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            CGS_ASSERT_STREAM_AT(liEventId == KI_EVENT_ACQUIRE_RESOURCE_RESPONSE, "Invalid event id received\n", CGS_ARTIST_FILE, 290);

            const CgsResource::Events::AcquireResourceResponse* lpAquireResourceResponse =
                reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);
            mDefColourCubePtr = lpAquireResourceResponse->GetHandle();
            mDefTintData.mpColourCube = mDefColourCubePtr.GetMemoryResource();
        }
        // fall through

    case E_PREPARE_LOAD_DICTIONARY:
        mePrepareStage = E_PREPARE_LOAD_DICTIONARY;
        lpOutput->LockForWrite();
        miResourceCnt = 0;
        lpOutput->GetResourceRequestResourceInterface()->LoadBundle(&mReceiverQueue, miResourceCnt++, KI_POOL_ENVIRONMENT, "EnvironmentSettings\\Dictionary.Bundle", false);
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
        // fall through

    case E_PREPARE_WF_LOAD_DICTIONARY:
        mePrepareStage = E_PREPARE_WF_LOAD_DICTIONARY;
        if (mReceiverQueue.GetCount() < miResourceCnt)
        {
            break;
        }
        liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
        CGS_ASSERT_STREAM_AT(liEventId == KI_EVENT_LOAD_BUNDLE_RESPONSE, "Invalid event id received\n", CGS_ARTIST_FILE, 333);
        // fall through

    case E_PREPARE_ACQUIRE_DICTIONARY:
        mePrepareStage = E_PREPARE_ACQUIRE_DICTIONARY;
        lpOutput->LockForWrite();
        {
            char lacResourceName[256];
            Dictionary::BuildResourceName(lacResourceName);

            miResourceCnt = 0;
            lpOutput->GetResourceRequestResourceInterface()->AcquireResource(&mReceiverQueue, miResourceCnt++, KI_POOL_ENVIRONMENT, lacResourceName);
        }
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
        // fall through

    case E_PREPARE_WF_ACQUIRE_DICTIONARY:
        mePrepareStage = E_PREPARE_WF_ACQUIRE_DICTIONARY;
        if (mReceiverQueue.GetCount() < miResourceCnt)
        {
            break;
        }
        {
            liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            CGS_ASSERT_STREAM_AT(liEventId == KI_EVENT_ACQUIRE_RESOURCE_RESPONSE, "Invalid event id received\n", CGS_ARTIST_FILE, 374);

            const CgsResource::Events::AcquireResourceResponse* lpAquireResourceResponse =
                reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);
            mDictionaryPtr = lpAquireResourceResponse->GetHandle();
        }
        // fall through

    case E_PREPARE_STREAMIN:
        mePrepareStage = E_PREPARE_STREAMIN;
        maiSeasons[miCurrSeason] = miSeasonCurrentlyPlaying;
        if (mbOverrideSeason)
        {
            maiSeasons[miCurrSeason] = miOverrideCurrentSeason - 1;
        }
        meStreamInStage  = E_STREAMIN_START;
        muStreamInTarget = static_cast<u8>(miCurrSeason);
        // fall through

    case E_PREPARE_WF_STREAMIN:
        mePrepareStage = E_PREPARE_WF_STREAMIN;
        if (!StreamIn(lpOutput))
        {
            break;
        }
        RequestNextSeason();
        // fall through

    case E_PREPARE_OPEN_JUNKYARD_LIGHTING_DATA:
        mePrepareStage = E_PREPARE_OPEN_JUNKYARD_LIGHTING_DATA;
        mAsyncOp.Open(KAC_JUNKYARD_LIGHTING_DATA_FILENAME, 0, 0, 0, 0);
        // fall through

    case E_PREPARE_WF_OPEN_JUNKYARD_LIGHTING_DATA:
        mePrepareStage = E_PREPARE_WF_OPEN_JUNKYARD_LIGHTING_DATA;
        if (!mAsyncOp.GetStatus(EA::Thread::kTimeoutImmediate))
        {
            break;
        }
        CGS_ASSERT_AT(mAsyncOp.GetStatus(EA::Thread::kTimeoutImmediate) == 1,
                      "mAsyncOp.GetStatus() == rw::core::filesys::AsyncOp::OPSTATUS_COMPLETE", CGS_ARTIST_FILE, 476);
        mpFileHandle = static_cast<rw::core::filesys::Handle*>(mAsyncOp.GetResultHandle());
        CGS_ASSERT_AT(static_cast<u32>(rw::core::filesys::GetSize(mpFileHandle)) < K_JUNKYARD_LIGHTING_DATA_BUFFER_SIZE - 1,
                      "(uint32_t)rw::core::filesys::GetSize(mpFileHandle) < K_JUNKYARD_LIGHTING_DATA_BUFFER_SIZE-1", CGS_ARTIST_FILE, 479);
        // fall through

    case E_PREPARE_READ_JUNKYARD_LIGHTING_DATA:
        mePrepareStage = E_PREPARE_READ_JUNKYARD_LIGHTING_DATA;
        mAsyncOp.Read(mpFileHandle, macJunkyardLightingBuffer, 0, K_JUNKYARD_LIGHTING_DATA_BUFFER_SIZE - 1, 0, 0, 0);
        // fall through

    case E_PREPARE_WF_READ_JUNKYARD_LIGHTING_DATA:
        mePrepareStage = E_PREPARE_WF_READ_JUNKYARD_LIGHTING_DATA;
        if (!mAsyncOp.GetStatus(EA::Thread::kTimeoutImmediate))
        {
            break;
        }
        CGS_ASSERT_AT(mAsyncOp.GetStatus(EA::Thread::kTimeoutImmediate) == 1,
                      "mAsyncOp.GetStatus() == rw::core::filesys::AsyncOp::OPSTATUS_COMPLETE", CGS_ARTIST_FILE, 498);
        {
            u32 luFileSize = static_cast<u32>(mAsyncOp.GetResultSize());
            mAsyncOp.Close(mpFileHandle, 0, 0, 0);
            macJunkyardLightingBuffer[luFileSize] = 0;
            ReadJunkyardLightingData(macJunkyardLightingBuffer, luFileSize);
        }
        mfTimeOfDayLowerBound = 28800.0f;   // 0x820CC768 (08:00)
        mfTimeOfDayUpperBound = 61200.0f;   // 0x820CAB98 (17:00)
        // fall through

    case E_PREPARE_DONE:
        // ARTIST stores 5 here (0x827D4FAC), so a second Prepare starts at the dictionary.
        mePrepareStage = E_PREPARE_LOAD_DICTIONARY;
        meReleaseStage = E_RELEASE_START;
        return true;
    }

    CGS_ASSERT_AT(mGlobalIrradianceManager.Prepare(), "mGlobalIrradianceManager.Prepare()", CGS_ARTIST_FILE, 521);
    return false;
}

// ---------------------------------------------------------------------------------------------
// @ 0x827C4EA0 (HOLES_DUMP.md).  void RequestNextSeason()   [DWARF BrnEnvironmentManager.h:189]
//
// Arm the stream-IN machine for the OTHER season slot and choose which season index it will load.
// Called by StreamOut @0x827D31C0 and by Prepare @0x827D4E28.
//
// The choice, in the console's priority order:
//   1. d:\Season.txt -- if the dev file exists, its first whitespace-delimited token is matched
//      against each SeasonData::macResourceName; a hit wins outright (and, notably, does NOT move
//      miSeasonCurrentlyPlaying).
//   2. the "Override season" debug var -- miSeasonCurrentlyPlaying = miOverrideNextSeason.
//   3. otherwise advance one season, wrapping on muSeasonCnt (the X360 `twllei r10, 0` is the
//      compiler's divide-by-zero trap on the modulus, not a source-level check).
// The chosen index lands in maiSeasons[ 1 - miCurrSeason ], the slot muStreamInTarget names
// (X360 `4 * (0x135 - miCurrSeason)` == &maiSeasons[1 - miCurrSeason]).
// ---------------------------------------------------------------------------------------------
void EnvironmentManager::RequestNextSeason()
{
    CGS_ASSERT_AT( meStreamOutStage >= E_STREAMOUT_REQUEST_NEXT_SEASON,
                "meStreamOutStage >= E_STREAMOUT_REQUEST_NEXT_SEASON" , CGS_ARTIST_FILE, 1305);

    meStreamInStage  = E_STREAMIN_START;
    muStreamInTarget = static_cast<u8>( 1 - miCurrSeason );

    Dictionary* lpDictionary = mDictionaryPtr.GetMemoryResource();

    // The artist override file (X360 only: PS3 has no such block).
    std::FILE* lpSeasonFile = std::fopen( KAC_SEASON_OVERRIDE_FILE, "r" );
    if ( lpSeasonFile != 0 )
    {
        char lacSeasonName[ 256 ];
        std::fscanf( lpSeasonFile, "%s", lacSeasonName );

        for ( s32 liSeason = 0; liSeason < static_cast<s32>( lpDictionary->muSeasonCnt ); ++liSeason )
        {
            if ( strcmp( lacSeasonName, lpDictionary->mpSeasonDatii[ liSeason ].macResourceName ) == 0 )
            {
                maiSeasons[ 1 - miCurrSeason ] = liSeason;
                std::fclose( lpSeasonFile );
                return;
            }
        }
        std::fclose( lpSeasonFile );
    }

    if ( mbOverrideSeason )
    {
        miSeasonCurrentlyPlaying = miOverrideNextSeason;
        maiSeasons[ 1 - miCurrSeason ] = miSeasonCurrentlyPlaying;
    }
    else
    {
        miSeasonCurrentlyPlaying = ( miSeasonCurrentlyPlaying + 1 ) % lpDictionary->muSeasonCnt;
        maiSeasons[ 1 - miCurrSeason ] = miSeasonCurrentlyPlaying;
    }
}

// ---------------------------------------------------------------------------------------------
// @ 0x827BEBD8.  void ReadJunkyardLightingData(const char*, uint32_t)
//                                                          [DWARF BrnEnvironmentManager.h:243]
//
// Parse ENVIRONMENTSETTINGS/JUNKYARDLIGHTING.DAT (a 738-byte text file, shipped) into
// maJunkyardLighting[] / muNumJunkyardLightingSetupsLoaded. The grammar, straight from the asm:
//   '#'  starts a comment that runs to the next '\n' (checked BEFORE everything else, so a '#'
//        inside braces would also comment -- reproduced)
//   '{'  opens a vector; the component index resets to 0
//   ','  advances the component index (asserting it stays < 3, and that a number was read)
//   '}'  closes a vector (asserting a number was read and that exactly two commas were seen)
//   anything else INSIDE braces is fed to strtod and stored at the current component
// The vectors alternate: the FIRST '}' of each pair stores the world POSITION, the SECOND
// normalises the direction, CLAMPS ITS Y into [-0.989, 0.989] and stores it as the key-light
// direction, then bumps the count. (X360 r25 starts at 1 -- the "expect a position next" latch.)
//
// Every constant is X360 rodata: flt_820CBD70 == +0.989, flt_820CBDB0 == -0.989 (DATA_DUMP.md;
// both are the neighbours of the two assert strings this function fires, which is an independent
// cross-check that the dump is aimed at the right bytes).
// ---------------------------------------------------------------------------------------------
void EnvironmentManager::ReadJunkyardLightingData( const char* lpcBuffer, u32 luSize )
{
    muNumJunkyardLightingSetupsLoaded = 0;
    u32 luComponent = 0;

    bool lbInBrackets    = false;
    bool lbInComment     = false;
    bool lbReadThisFloat = false;

    bool lbReadingJunkyardPosition = true;

    Vector3 lCurrentVector;

    for ( u32 luI = 0; luI < luSize; ++luI )
    {
        char lc = lpcBuffer[ luI ];

        if ( lbInComment )
        {
            if ( lc == '\n' )
            {
                lbInComment = false;
            }
        }
        else if ( lc == '#' )
        {
            lbInComment = true;
        }
        else if ( lbInBrackets )
        {
            if ( lc == ',' )
            {
                ++luComponent;
                CGS_ASSERT_AT( luComponent < 3, "Error parsing junkyard lighting data", CGS_ARTIST_FILE, 1904 );
                CGS_ASSERT_AT( lbReadThisFloat, "Error parsing junkyard lighting data", CGS_ARTIST_FILE, 1905 );
                lbReadThisFloat = false;
            }
            else if ( lc == '}' )
            {
                CGS_ASSERT_AT( lbReadThisFloat, "Error parsing junkyard lighting data", CGS_ARTIST_FILE, 1910 );
                CGS_ASSERT_AT( luComponent == 2, "Error parsing junkyard lighting data", CGS_ARTIST_FILE, 1911 );
                lbInBrackets = false;

                if ( lbReadingJunkyardPosition )
                {
                    maJunkyardLighting[ muNumJunkyardLightingSetupsLoaded ].mJunkyardPosition = lCurrentVector;
                    lbReadingJunkyardPosition = false;
                }
                else
                {
                    lCurrentVector = rw::math::vpu::Normalize( lCurrentVector );

                    // Keep the key light off the vertical.
                    if ( lCurrentVector.Y() > 0.98900002f /* 0x820CBD70 */ )
                    {
                        lCurrentVector.SetY( 0.98900002f /* 0x820CBD70 */ );
                    }
                    else if ( lCurrentVector.Y() < -0.98900002f /* 0x820CBDB0 */ )
                    {
                        lCurrentVector.SetY( -0.98900002f /* 0x820CBDB0 */ );
                    }

                    maJunkyardLighting[ muNumJunkyardLightingSetupsLoaded ].mKeyLightDirection = lCurrentVector;
                    lbReadingJunkyardPosition = true;
                    ++muNumJunkyardLightingSetupsLoaded;
                    CGS_ASSERT_AT( muNumJunkyardLightingSetupsLoaded < KU_MAX_JUNKYARD_LIGHTING_SETUPS,
                                   "muNumJunkyardLightingSetupsLoaded < KU_MAX_NUM_JUNKYARDS", CGS_ARTIST_FILE, 1938 );
                }
            }
            else
            {
                char* lpcEndPtr;
                f32   lfCurrentValue = static_cast<f32>( std::strtod( &lpcBuffer[ luI ], &lpcEndPtr ) );
                CGS_ASSERT_AT( lpcEndPtr != &lpcBuffer[ luI ], "Error parsing junkyard lighting data", CGS_ARTIST_FILE, 1946 );
                lbReadThisFloat = true;

                s32 liFloatLength = static_cast<s32>( lpcEndPtr - &lpcBuffer[ luI ] );
                CGS_ASSERT_AT( liFloatLength > 0, "liFloatLength > 0", CGS_ARTIST_FILE, 1951 );
                lCurrentVector.SetComponent( luComponent, lfCurrentValue );
                luI += liFloatLength - 1;
            }
        }
        else if ( lc == '{' )
        {
            lbInBrackets    = true;
            luComponent     = 0;
            lbReadThisFloat = false;
        }
    }
}

}
}

#undef CGS_ARTIST_FILE
