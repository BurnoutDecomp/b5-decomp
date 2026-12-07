#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS // ARTIST 0x827C3048 and 0x827C30E8 use the absolute ResourcePtr assertion path.
#include "GameSource/World/EnvironmentManager/BrnEnvironmentManager.h"
#include <vectorintrinsics.h>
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
    const f32 KF_DEF_TIME_OF_DAY_UPPER_BOUND   = 61200.0f;       // flt_820CAB98  (17:00)
    const f32 KF_DEF_TIME_OF_DAY_LOWER_BOUND   = 28800.0f;       // flt_820CC768  (08:00)
    const f32 KF_SUN_ELEV_TOD_LOWER_BOUND      = 32400.0f;       // flt_8201C214  (09:00)
    const f32 KF_SUN_ELEV_TOD_UPPER_BOUND      = 57600.0f;       // flt_820CC764  (16:00)
    const f32 KF_DEF_WHITE_LEVEL               = 0.5f;           // flt_82001DA0
    const f32 KF_JUNKYARD_TIME_OF_DAY_SECONDS  = 64800.0f;       // flt_82F307F0  (18:00)
    const f32 KF_JUNKYARD_NEAREST_DISTANCE_SENTINEL = 100000.0f; // flt_820080E8
    // ARTIST CRT initializer 82C6AA08..AA44 writes unk_8300F410.
    // The Y lane comes from 820CBDB0 (BF7D2F1B); the other lanes are zero.
    const Vector3 K_DEFAULT_JUNKYARD_KEY_LIGHT_DIRECTION(0.0f, -0.9890000224113464f, 0.0f);

    // CalcKeyLightDirection's time-of-day -> elevation-angle mapping.
    const f32 KF_SUN_ELEVATION_ZERO_SECONDS    = 23400.0f;       // flt_820CAA7C  (06:30)
    const f32 KF_RADIANS_PER_SECOND_OF_DAY     = 7.2722054e-5f;  // flt_820CAA78  (2*pi / 86400)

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
    if (meBlendMode >= E_BLENDMODE_PAUSED)
    {
        if (!lbPause)
        {
            CGS_ASSERT_AT(meBlendMode == E_BLENDMODE_PAUSED, "Tyring to unpause a blocking op", CGS_ARTIST_FILE, 636);
            meBlendMode = meBlendModePaused;
        }
        return true;
    }

    if (lbPause)
    {
        meBlendModePaused = meBlendMode;
        meBlendMode = E_BLENDMODE_PAUSED;
    }
    return false;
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
    // The tool's "blocking operation" state is the value 3 -- one PAST the DWARF EBlendMode's
    // last enumerator (E_BLENDMODE_PAUSED == 2). The X360 stores the literal 3 into the same
    // word, so the enum simply has an unnamed reserved state; spelled with an explicit cast
    // (the value is inside the enum's underlying bit range, so this is well defined) rather
    // than by inventing an enumerator name the DWARF does not have.
    const EBlendMode KE_BLENDMODE_TOOL_BLOCKING = static_cast<EBlendMode>(3);

    if (meBlendMode >= KE_BLENDMODE_TOOL_BLOCKING)
    {
        if (!lbPause)
        {
            CGS_ASSERT_AT(meBlendMode == KE_BLENDMODE_TOOL_BLOCKING, "Tyring to unpause a blocking op", CGS_ARTIST_FILE, 675);
            meBlendMode = meBlendModePaused;
        }
        return true;
    }

    if (lbPause)
    {
        meBlendModePaused        = meBlendMode;
        meBlendMode              = KE_BLENDMODE_TOOL_BLOCKING;
        miToolUpdateFrameCounter = 0;
    }
    return false;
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
    const Keyframe& lrK0 = *lrBlendFrame.mapKeyframes[0];
    const Keyframe& lrK1 = *lrBlendFrame.mapKeyframes[1];
    const Keyframe& lrK2 = *lrBlendFrame.mapKeyframes[2];
    const Keyframe& lrK3 = *lrBlendFrame.mapKeyframes[3];

    const float lfW0 = lrBlendFrame.mafWeights[0];
    const float lfW1 = lrBlendFrame.mafWeights[1];
    const float lfW2 = lrBlendFrame.mafWeights[2];
    const float lfW3 = lrBlendFrame.mafWeights[3];

    mScattering.SetToBlend(lrK0.mScattering, lfW0, lrK1.mScattering, lfW1,
                           lrK2.mScattering, lfW2, lrK3.mScattering, lfW3);
    mLighting.SetToBlend(lrK0.mLighting, lfW0, lrK1.mLighting, lfW1,
                         lrK2.mLighting, lfW2, lrK3.mLighting, lfW3);
    mClouds.SetToBlend(lrK0.mClouds, lfW0, lrK1.mClouds, lfW1,
                       lrK2.mClouds, lfW2, lrK3.mClouds, lfW3);
}

// @ 0x827C5018. Tool blend setup. Once every 30 frames (miToolUpdateFrameCounter gate)
// re-parse the light-setup text file into a fresh keyframe and stamp four copies of it
// into the manager's tool-keyframe slots; then point the blend frame at those four slots
// with an equal 0.25 weight each. Returns whether the file was re-read this frame.
bool EnvironmentManager::SetupUpdateFromToolBlend(BlendFrame& lrBlendFrame)
{
    const bool lbReloaded = (miToolUpdateFrameCounter == 0);
    miToolUpdateFrameCounter = (miToolUpdateFrameCounter + 1) % 30;

    if (lbReloaded)
    {
        Keyframe lKeyframe;
        lKeyframe.Construct();

        // Scratch out-params the parser fills; only the keyframe is kept (the colour-cube
        // name/weight arrays and the debug name are discarded on the tool path).
        char  lacColourCubes[4][256];
        float lafColourCubeWeights[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        char  lacName[256];
        memset(lacColourCubes, 0, sizeof(lacColourCubes));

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

namespace
{
    // flt_82001C98 (0x3F800000) -- the numerator of the ScattCoeffs reciprocal. The console does a
    // real `lfs`/`fdivs`, not a vrefp estimate, so this is an exact 1.0f divide.
    const f32 KF_SCATT_RANGE_NUMERATOR = 1.0f;

    // flt_820CD130 (0x3903126F) -- exactly the float nearest 1/8000. Converts a cloud layer's world
    // -space scale into the shader's UV scale.
    const f32 KF_CLOUD_SCALE_TO_UV = 0.000125000006f;

    // The X360 builds every 16-byte constant by writing lanes into a stack quad and storing it with
    // one stvx128. These helpers are that quad-build spelled out; they are templates only because
    // rw::math::vpu::Vector2 / Vector3 / Vector4 are distinct types with the same four lanes.
    inline __vector4 LoadQuad(const f32 lafLanes[4])
    {
        __vector4 lValue;
        memcpy(&lValue, lafLanes, sizeof(lValue));
        return lValue;
    }

    inline __vector4 SplatQuad(f32 lfValue)
    {
        CGS_ALIGN(16) const f32 lafLanes[4] = { lfValue, lfValue, lfValue, lfValue };
        return LoadQuad(lafLanes);
    }

    template <typename T>
    inline void SetQuad(T& lrOut, f32 lfX, f32 lfY, f32 lfZ, f32 lfW)
    {
        CGS_ALIGN(16) const f32 lafLanes[4] = { lfX, lfY, lfZ, lfW };
        lrOut.mV = LoadQuad(lafLanes);
    }

    template <typename T>
    inline void CopyQuad(T& lrOut, const f32 lafLanes[4])
    {
        lrOut.mV = LoadQuad(lafLanes);
    }

    inline void StoreQuad(f32 lafLanes[4], const Vector3& lrValue)
    {
        memcpy(lafLanes, &lrValue.mV, sizeof(lrValue.mV));
    }

    inline Vector3 MakeScaledVector3(const f32 lafLanes[4], f32 lfScale)
    {
        return Vector3(__vmulfp(LoadQuad(lafLanes), SplatQuad(lfScale)));
    }

    template <typename T>
    inline void ScaleQuad(T& lrValue, f32 lfScale)
    {
        lrValue.mV = __vmulfp(lrValue.mV, SplatQuad(lfScale));
    }

    template <typename T>
    inline void ScaleQuadRGB(T& lrValue, f32 lfScale)
    {
        CGS_ALIGN(16) const f32 lafScale[4] = { lfScale, lfScale, lfScale, 1.0f };
        lrValue.mV = __vmulfp(lrValue.mV, LoadQuad(lafScale));
    }

    inline void ScaleMatrixRows(Matrix44& lrMatrix, f32 lfScale)
    {
        ScaleQuad(lrMatrix.xAxis, lfScale);
        ScaleQuad(lrMatrix.yAxis, lfScale);
        ScaleQuad(lrMatrix.zAxis, lfScale);
        ScaleQuad(lrMatrix.wAxis, lfScale);
    }
}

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
    // ---- the SKY half of the scattering block ------------------------------------------------
    // Each of these is four `lfs` into one stack quad + one `stvx128`: the .w lane carries the
    // matching exponent / darkening scalar, which is what the "...ColourPow" / "...ColourDrk"
    // halves of the names refer to.
    SetQuad(lOutputSkyTopColourDrk,
            mScattering.mv3SkyTopColour[0], mScattering.mv3SkyTopColour[1],
            mScattering.mv3SkyTopColour[2], mScattering.mfSkyDrk);
    SetQuad(lOutputSkyHorColourPow,
            mScattering.mv3SkyHorColour[0], mScattering.mv3SkyHorColour[1],
            mScattering.mv3SkyHorColour[2], mScattering.mfSkyHorPow);
    SetQuad(lOutputSkySunColourPow,
            mScattering.mv3SkySunColour[0], mScattering.mv3SkySunColour[1],
            mScattering.mv3SkySunColour[2], mScattering.mfSkySunPow);
    // 0x827D0184 `stw r30, 0(r11)` writes the fourth lane of this one as 0.
    SetQuad(lOutputSkyHorBleedSclPow,
            mScattering.mfSkyHorBleedScl, mScattering.mfSkyHorBleedPow,
            mScattering.mfSkySunBleedPow, 0.0f);

    // ---- debug/tool override: drive the scattering colours from the sky colours ---------------
    // 0x827D0194. FALSE at Construct, and only the environment DebugComponent / the light-setup
    // tool flip it, so this arm is off in the shipped flow -- but it is real console code and it
    // WRITES THROUGH to mScattering (three `stvx128 v, r31, 0x590 / 0x5A0 / 0x5B0` plus six `stfs`),
    // so the members read below see the copy. The vector copies move all four lanes.
    if (mbSetScattColsFromSky)
    {
        for (u32 luLane = 0u; luLane < 4u; ++luLane)
        {
            mScattering.mv3ScattTopColour[luLane] = mScattering.mv3SkyTopColour[luLane];
            mScattering.mv3ScattHorColour[luLane] = mScattering.mv3SkyHorColour[luLane];
            mScattering.mv3ScattSunColour[luLane] = mScattering.mv3SkySunColour[luLane];
        }
        mScattering.mfScattDrk         = mScattering.mfSkyDrk;
        mScattering.mfScattHorPow      = mScattering.mfSkyHorPow;
        mScattering.mfScattSunPow      = mScattering.mfSkySunPow;
        mScattering.mfScattHorBleedScl = mScattering.mfSkyHorBleedScl;
        mScattering.mfScattHorBleedPow = mScattering.mfSkyHorBleedPow;
        mScattering.mfScattSunBleedPow = mScattering.mfSkySunBleedPow;
    }

    // ---- the SCATTERING (fog / aerial perspective) half ---------------------------------------
    SetQuad(lOutputScattTopColourDrk,
            mScattering.mv3ScattTopColour[0], mScattering.mv3ScattTopColour[1],
            mScattering.mv3ScattTopColour[2], mScattering.mfScattDrk);
    SetQuad(lOutputScattHorColourPow,
            mScattering.mv3ScattHorColour[0], mScattering.mv3ScattHorColour[1],
            mScattering.mv3ScattHorColour[2], mScattering.mfScattHorPow);
    SetQuad(lOutputScattSunColourPow,
            mScattering.mv3ScattSunColour[0], mScattering.mv3ScattSunColour[1],
            mScattering.mv3ScattSunColour[2], mScattering.mfScattSunPow);
    SetQuad(lOutputScattHorBleedSclPow,
            mScattering.mfScattHorBleedScl, mScattering.mfScattHorBleedPow,
            mScattering.mfScattSunBleedPow, 0.0f);

    // 0x827D02A8-0x827D02E8. The shader evaluates
    //     CalculateScattering = pow(saturate(d*x - y), z) * w
    // so .x = 1/(far - near), .y = near/(far - near), .z = ScattPow, .w = ScattCap.
    const f32 lfInverseScattRange =
        KF_SCATT_RANGE_NUMERATOR / (mScattering.mafScattDist[1] - mScattering.mafScattDist[0]);
    SetQuad(lOutputScattCoeffs,
            lfInverseScattRange,
            mScattering.mafScattDist[0] * lfInverseScattRange,
            mScattering.mfScattPow,
            mScattering.mfScattCap);

    // ---- the key light (sun) direction --------------------------------------------------------
    // 0x827D02EC. Same shape as CalcKeyLightDirection @0x827B0638, except that this one publishes
    // BOTH the clamped direction (what the world is lit by) and the UNBIASED one (the raw time of
    // day; the caller stores it at BrnShaderConstantsFrame+0x300).
    if (mbOverrideKeyLightDirection)
    {
        lOutputKeyLightDirection         = mOverrideKeyLightDirection;
        lOutputUnbiasedKeyLightDirection = mOverrideKeyLightDirection;
    }
    else
    {
        // fsel pair @0x827D0350 / 0x827D0358: min against the upper bound, then max against the
        // lower bound -- clamp into the sun-elevation window (09:00..16:00 by default), so the
        // published sun never sits low enough to light the world from the side.
        f32 lfClampedTimeOfDay = mfTimeOfDay;
        if (lfClampedTimeOfDay > mfSunElevTodUBound)
        {
            lfClampedTimeOfDay = mfSunElevTodUBound;
        }
        if (lfClampedTimeOfDay < mfSunElevTodLBound)
        {
            lfClampedTimeOfDay = mfSunElevTodLBound;
        }

        // The RAW call goes first in the asm (its result is stored to the sp+0xE4 out-param before
        // the second call is set up). The two calls are independent; the order is kept anyway.
        lOutputUnbiasedKeyLightDirection =
            ComputeKeyLightDirection((mfTimeOfDay - KF_SUN_ELEVATION_ZERO_SECONDS)
                                         * KF_RADIANS_PER_SECOND_OF_DAY,
                                     mfSunRigRotation, mfSunTiltAtHorizon, mfSunTiltAtMidday);
        lOutputKeyLightDirection =
            ComputeKeyLightDirection((lfClampedTimeOfDay - KF_SUN_ELEVATION_ZERO_SECONDS)
                                         * KF_RADIANS_PER_SECOND_OF_DAY,
                                     mfSunRigRotation, mfSunTiltAtHorizon, mfSunTiltAtMidday);
    }

    // ---- lighting + clouds: straight 16-byte copies out of the blended sub-blocks --------------
    // (`lvx128 v0, r31, <offset>` / `stvx128 v0, r0, <out>` -- ALL FOUR lanes, which matters
    // because the white-level pass below multiplies all four of them.)
    CopyQuad(lOutputKeyLightColour,         mLighting.mv3KeyLightColour);
    CopyQuad(lOutputKeyLightSpecularColour, mLighting.mv3SpecularColour);
    CopyQuad(lOutputCloud0LiteColour,       mClouds.mav3LayerLiteColour[0]);
    CopyQuad(lOutputCloud1LiteColour,       mClouds.mav3LayerLiteColour[1]);
    CopyQuad(lOutputCloud0DarkColour,       mClouds.mav3LayerDarkColour[0]);
    CopyQuad(lOutputCloud1DarkColour,       mClouds.mav3LayerDarkColour[1]);

    // The three per-layer scalar pairs; `std r30, 0(rX)` zeroes the upper half of each quad.
    SetQuad(lOutputCloudOpacity,
            mClouds.mafLayerOpacity[0],    mClouds.mafLayerOpacity[1],    0.0f, 0.0f);
    SetQuad(lOutputCloudDensity,
            mClouds.mafLayerDensity[0],    mClouds.mafLayerDensity[1],    0.0f, 0.0f);
    SetQuad(lOutputCloudFeathering,
            mClouds.mafLayerFeathering[0], mClouds.mafLayerFeathering[1], 0.0f, 0.0f);

    // 0x827D046C-0x827D04C8. THE ONE REAL SHUFFLE IN THIS FUNCTION, decoded from the two permute
    // masks in .data (DATA_DUMP.md; vperm takes byte i from (vA||vB)[mask[i] & 0x1F]):
    //     unk_82CDA400 = 08090A0B 1C1D1E1F 00010203 00010203
    //     unk_82CDA3C0 = 00010203 00010203 00010203 14151617
    //   v12 = splat(mCloud0Disp.x)                        (vspltw .., 0)
    //   v13 = splat(mCloud0Disp.y)                        (vspltw .., 1)
    //   vperm v13, v12, v13, unk_82CDA3C0     -> (x, x, x, y)
    //   v0  = splat(mafLayerScale[0] * 1/8000)            (lvlx + vspltw .., 0)
    //   vperm v0,  v0,  v0,  unk_82CDA400     -> (s, s, s, s)     [a no-op on a splat]
    //   vsldoi v0, v13, v0, 8                 -> (v13.w2, v13.w3, v0.w0, v0.w1) == (x, y, s, s)
    // so .xy is the accumulated cloud-layer-0 UV OFFSET and .zw its SCALE -- exactly what the name
    // says. (The same vsldoi-8 idiom re-appears at 0x827D0738 over the white level; decoding it
    // there yields (w, w, w, 1), which is the only shape that leaves the ".w is a power, do not
    // scale it" constants intact -- an independent check that this mask decode is right.)
    const f32 lfCloud0Scale = mClouds.mafLayerScale[0] * KF_CLOUD_SCALE_TO_UV;
    SetQuad(lOutputCloud0ScaleAndOffset,
            mCloud0Disp.mV.x, mCloud0Disp.mV.y, lfCloud0Scale, lfCloud0Scale);

    // ---- the irradiance rig -------------------------------------------------------------------
    // 0x827D04CC. Also FALSE at Construct (only the debug component flips it), so it is off in the
    // shipped flow; reconstructed because it is real console code. It OVERWRITES the six fill
    // colours in mLighting that the ComputeIrradiance block below then reads.
    //
    // ARGUMENT ORDER IS FROM THE ASM, NOT FROM MEMORY ORDER: r3..r8 are loaded at 0x827D0500 /
    // 0x827D04F8 / 0x827D04F0 / 0x827D04E8 / 0x827D04E0 / 0x827D04D8 with this+0x610, +0x620,
    // +0x640, +0x630, +0x650, +0x660 -- note r5 = 0x640 (LEFT fill) and r6 = 0x630 (RIGHT fill),
    // i.e. the third and fourth references are swapped relative to the LightingData member order.
    //
    // [FLAG type-bridge] LightingData still stores its colours as `f32[4]`, so the six `Vector3&`
    // out-references the DWARF declares cannot be formed without a reinterpret cast. The six locals
    // below are seeded from the members and written back, which is identical to passing the members
    // directly (nothing else can observe them across the call). RETIRE when LightingData's members
    // are retyped to Vector3 -- see the CROSS-GROUP note in this group's report; the retype also
    // has to move the three keyframe/manager tail pads, so it is deliberately not done here.
    if (mbSetIrradianceFromSky)
    {
        Vector3 lKeyFillColour;     CopyQuad(lKeyFillColour,    mLighting.mv3KeyFillColour);
        Vector3 lShadowFillColour;  CopyQuad(lShadowFillColour, mLighting.mv3ShadowFillColour);
        Vector3 lLeftFillColour;    CopyQuad(lLeftFillColour,   mLighting.mv3LeftFillColour);
        Vector3 lRightFillColour;   CopyQuad(lRightFillColour,  mLighting.mv3RightFillColour);
        Vector3 lUpFillColour;      CopyQuad(lUpFillColour,     mLighting.mv3UpFillColour);
        Vector3 lDownFillColour;    CopyQuad(lDownFillColour,   mLighting.mv3DownFillColour);

        ComputeIrradianceRigFromSky(lKeyFillColour, lShadowFillColour,
                                    lLeftFillColour, lRightFillColour,
                                    lUpFillColour, lDownFillColour,
                                    lOutputSkyTopColourDrk,      // v1
                                    lOutputSkyHorColourPow,      // v2
                                    lOutputSkySunColourPow,      // v3
                                    lOutputSkyHorBleedSclPow,    // v4
                                    lOutputKeyLightDirection);   // v5

        StoreQuad(mLighting.mv3KeyFillColour,    lKeyFillColour);
        StoreQuad(mLighting.mv3ShadowFillColour, lShadowFillColour);
        StoreQuad(mLighting.mv3LeftFillColour,   lLeftFillColour);
        StoreQuad(mLighting.mv3RightFillColour,  lRightFillColour);
        StoreQuad(mLighting.mv3UpFillColour,     lUpFillColour);
        StoreQuad(mLighting.mv3DownFillColour,   lDownFillColour);
    }

    // 0x827D0508-0x827D0620. The six fill colours, each scaled by the ambient scale (the console
    // splats mfAmbientIrradianceScale into six separate stack quads and issues six vmulfp128s),
    // plus the key light direction. Vector-register order v1..v7 = direction, key, shadow, right,
    // left, up, down -- MEMORY order this time (v4 = 0x630 right, v5 = 0x640 left), the opposite of
    // the ComputeIrradianceRigFromSky call above.
    const f32 lfAmbientIrradianceScale = mLighting.mfAmbientIrradianceScale;
    mGlobalIrradianceManager.ComputeIrradiance(
            lOutputKeyLightDirection,
            MakeScaledVector3(mLighting.mv3KeyFillColour,    lfAmbientIrradianceScale),
            MakeScaledVector3(mLighting.mv3ShadowFillColour, lfAmbientIrradianceScale),
            MakeScaledVector3(mLighting.mv3RightFillColour,  lfAmbientIrradianceScale),
            MakeScaledVector3(mLighting.mv3LeftFillColour,   lfAmbientIrradianceScale),
            MakeScaledVector3(mLighting.mv3UpFillColour,     lfAmbientIrradianceScale),
            MakeScaledVector3(mLighting.mv3DownFillColour,   lfAmbientIrradianceScale));

    // 0x827D0624-0x827D06C4. Three calls, colour channel 0/1/2, each into a 64-byte stack matrix
    // that is then copied out four rows at a time. The console alternates between two stack buffers
    // (var_120 for R and B, var_E0 for G) -- pure temporary reuse, no aliasing.
    lOutputIrradianceMatrixR = mGlobalIrradianceManager.GetIrradianceMatrix(0u);
    lOutputIrradianceMatrixG = mGlobalIrradianceManager.GetIrradianceMatrix(1u);
    lOutputIrradianceMatrixB = mGlobalIrradianceManager.GetIrradianceMatrix(2u);

    // 0x827D070C. `lvx128 v0, r31, 0x7C0` == mGlobalIrradianceManager + 0xC0 == its average colour
    // (DWARF BrnGlobalIrradianceManager.h:91 mAverageIrradianceColour, accessor at :60).
    lOutputAverageIrradianceColour = mGlobalIrradianceManager.GetAverageIrradianceColour();

    // ---- the white-level pass -----------------------------------------------------------------
    // 0x827D0718-0x827D088C. TWO different broadcasts of mfWhiteLevel, and which constant gets which
    // is load-bearing:
    //   (w, w, w, 1)  for the six sky/scattering Vector4s, so the exponent / darkening scalar in .w
    //                 survives untouched;
    //   (w, w, w, w)  for everything that is a pure colour -- key light, specular, the four cloud
    //                 colours, all twelve irradiance-matrix rows and the average irradiance colour.
    // The two BleedSclPow vectors, ScattCoeffs, the three cloud scalar pairs, the cloud scale/offset
    // and BOTH key-light directions are deliberately NOT scaled.
    const f32 lfWhiteLevel = mfWhiteLevel;

    ScaleQuadRGB(lOutputSkyTopColourDrk,   lfWhiteLevel);
    ScaleQuadRGB(lOutputSkyHorColourPow,   lfWhiteLevel);
    ScaleQuadRGB(lOutputSkySunColourPow,   lfWhiteLevel);
    ScaleQuadRGB(lOutputScattTopColourDrk, lfWhiteLevel);
    ScaleQuadRGB(lOutputScattHorColourPow, lfWhiteLevel);
    ScaleQuadRGB(lOutputScattSunColourPow, lfWhiteLevel);

    ScaleQuad(lOutputKeyLightColour,         lfWhiteLevel);
    ScaleQuad(lOutputKeyLightSpecularColour, lfWhiteLevel);
    ScaleQuad(lOutputCloud0LiteColour,       lfWhiteLevel);
    ScaleQuad(lOutputCloud1LiteColour,       lfWhiteLevel);
    ScaleQuad(lOutputCloud0DarkColour,       lfWhiteLevel);
    ScaleQuad(lOutputCloud1DarkColour,       lfWhiteLevel);

    ScaleMatrixRows(lOutputIrradianceMatrixR, lfWhiteLevel);
    ScaleMatrixRows(lOutputIrradianceMatrixG, lfWhiteLevel);
    ScaleMatrixRows(lOutputIrradianceMatrixB, lfWhiteLevel);

    ScaleQuad(lOutputAverageIrradianceColour, lfWhiteLevel);

    // 0x827D0870-0x827D08B4. One more multiply, on the specular colour only, by the file-scope
    // tweakable gfSpecularScale (X360 0x82F307E8; 1.0f in the shipped image). The console builds the
    // splat through a stack quad whose upper three lanes are zeroed and then `vspltw ..,0`, so it is
    // a full four-lane multiply by the scalar.
    ScaleQuad(lOutputKeyLightSpecularColour, gfSpecularScale);

    // 0x827D08B8. Published last and unscaled: the caller needs it to build HDRConstants
    // (w, 1/w, 0, 0) and to put the white level in .w of the fog colour constant.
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

    // BlendFrame::Construct, inlined as a 4-iteration loop.
    for (int liIndex = 0; liIndex < 4; ++liIndex)
    {
        mBlendFrame.mapKeyframes[liIndex] = 0;
        mBlendFrame.mafWeights[liIndex]   = 0.0f;
    }

    mScattering.Construct();
    mLighting.Construct();
    mClouds.Construct();

    mfCloudDistanceCurve   = 1.0f;
    mbSetScattColsFromSky  = false;
    mbSetIrradianceFromSky = false;

    mbUseDefaultEffects     = false;
    mbOverrideSeason        = false;
    miOverrideCurrentSeason = 1;
    miOverrideNextSeason    = 1;
    miOverrideKeyframe      = 1;

    mfTimeOfDayUpperBound = KF_DEF_TIME_OF_DAY_UPPER_BOUND;
    mfTimeOfDayLowerBound = KF_DEF_TIME_OF_DAY_LOWER_BOUND;
    mfSunElevTodLBound    = KF_SUN_ELEV_TOD_LOWER_BOUND;
    mfSunElevTodUBound    = KF_SUN_ELEV_TOD_UPPER_BOUND;

    mbJunkyardLightingSetup     = false;
    mbOverrideKeyLightDirection = false;
    mfWhiteLevel                = KF_DEF_WHITE_LEVEL;

    mCloud0Disp.mV.x = 0.0f;
    mCloud0Disp.mV.y = 0.0f;
    mCloud0Disp.mV.z = 0.0f;
    mCloud0Disp.mV.w = 0.0f;

    // ARTIST @0x827CA7DC..0x827CA94C; register the actual engine values.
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
    lDebugInterface.RegisterVariable(&gfBloomThresholdScale, "Environment", "Bloom threshold scale");
    lDebugInterface.RegisterVariable(&gfSpecularScale, "Environment", "Specular scale");
    lDebugInterface.SetRange(&gfBloomLuminanceScale, 0.0f, 5.0f);
    lDebugInterface.SetRange(&gfBloomThresholdScale, 0.0f, 5.0f);
    lDebugInterface.SetRange(&gfSpecularScale, 0.0f, 5.0f);
    lDebugInterface.SetStep(&gfBloomLuminanceScale, 0.1f);
    lDebugInterface.SetStep(&gfBloomThresholdScale, 0.1f);
    lDebugInterface.SetStep(&gfSpecularScale, 0.1f);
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

    // fsel-pair clamp: min against the upper bound first, then max against the lower bound.
    f32 lfClampedTimeOfDay = mfTimeOfDay;
    if (lfClampedTimeOfDay > mfSunElevTodUBound)
    {
        lfClampedTimeOfDay = mfSunElevTodUBound;
    }
    if (lfClampedTimeOfDay < mfSunElevTodLBound)
    {
        lfClampedTimeOfDay = mfSunElevTodLBound;
    }

    const f32 lfKeyLightElevation =
        (lfClampedTimeOfDay - KF_SUN_ELEVATION_ZERO_SECONDS) * KF_RADIANS_PER_SECOND_OF_DAY;

    return ComputeKeyLightDirection(lfKeyLightElevation,
                                    mfSunRigRotation,
                                    mfSunTiltAtHorizon,
                                    mfSunTiltAtMidday);
}

// @ 0x827B0F98. Enter the junkyard's fixed lighting: pin the time of day to 18:00, force the
// key-light direction, and pick the direction from whichever loaded junkyard setup is nearest
// to the camera.
void EnvironmentManager::EnableJunkyardLightingSetup()
{
    CGS_ASSERT_AT(!mbJunkyardLightingSetup, "!mbJunkyardLightingSetup", CGS_ARTIST_FILE, 1828);

    mfTimeBeforeEnteringJunkyard = mfTimeOfDay;

    f32 lfNearestDistance = KF_JUNKYARD_NEAREST_DISTANCE_SENTINEL;

    mbJunkyardLightingSetup     = true;
    mbOverrideKeyLightDirection = true;
    mfTimeOfDayUpperBound       = KF_JUNKYARD_TIME_OF_DAY_SECONDS;
    SetTimeOfDay_Seconds(KF_JUNKYARD_TIME_OF_DAY_SECONDS);
    mOverrideKeyLightDirection  = K_DEFAULT_JUNKYARD_KEY_LIGHT_DIRECTION;

    for (u32 luIndex = 0; luIndex < muNumJunkyardLightingSetupsLoaded; ++luIndex)
    {
        const JunkyardLighting& lrSetup = maJunkyardLighting[luIndex];

        // Magnitude(camera - setupPosition). The X360 does vmsum3fp128 + vrsqrtefp with two
        // Newton-Raphson refinements and a vsel that maps a zero-length difference to 0
        // rather than NaN; lowered here to the equivalent scalar length.
        const f32 lfDeltaX = mCurrentCameraPosition.mV.x - lrSetup.mJunkyardPosition.mV.x;
        const f32 lfDeltaY = mCurrentCameraPosition.mV.y - lrSetup.mJunkyardPosition.mV.y;
        const f32 lfDeltaZ = mCurrentCameraPosition.mV.z - lrSetup.mJunkyardPosition.mV.z;
        const f32 lfDistanceSquared =
            (lfDeltaX * lfDeltaX) + (lfDeltaY * lfDeltaY) + (lfDeltaZ * lfDeltaZ);
        const f32 lfDistance = (lfDistanceSquared == 0.0f) ? 0.0f : sqrtf(lfDistanceSquared);

        if (lfNearestDistance > lfDistance)
        {
            lfNearestDistance          = lfDistance;
            mOverrideKeyLightDirection = lrSetup.mKeyLightDirection;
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
    mfTimeOfDayUpperBound       = KF_DEF_TIME_OF_DAY_UPPER_BOUND;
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
void EnvironmentManager::GenerateEffects(BrnEffectsFrame* lpFrame0, BrnEffectsFrame* lpFrame1,
                                         BrnEffectsFrame* lpFrame2, BrnEffectsFrame* lpFrame3)
{
    BrnEffectsFrame* const lapFrames[4] = { lpFrame0, lpFrame1, lpFrame2, lpFrame3 };

    for (u32 luSlot = 0; luSlot < 4; ++luSlot)
    {
        BrnEffectsFrame* const lpFrame    = lapFrames[luSlot];
        const Keyframe*  const lpKeyframe = mBlendFrame.mapKeyframes[luSlot];
        const f32              lfWeight   = mBlendFrame.mafWeights[luSlot];

        BrnEffects::TintData lTintData;

        if (mbUseDefaultEffects || lpKeyframe == 0)
        {
            BrnEffects::BloomData lBloomData;
            lBloomData.Construct();

            BrnEffects::VignetteData lVignetteData;
            lVignetteData.Construct();

            lTintData.mpColourCube = mpDefTintData;

            lpFrame->SetBloomData(lBloomData, KF_DEF_EFFECTS_LAYER_WEIGHT);
            lpFrame->SetVignetteData(lVignetteData, KF_DEF_EFFECTS_LAYER_WEIGHT);
            lpFrame->SetTintData(lTintData, KF_DEF_EFFECTS_LAYER_TINT_WEIGHT);
        }
        else
        {
            // The keyframe's +0x80 import slot, widened to the host pointer on read (Ptr32::Get(),
            // the project's low-4 GB convention -- see BrnEnvironmentKeyframe.h). One word in, one
            // pointer out; the console's `lwz r11, 0x80(kf)` / `stw r11, 0x110(frame)` verbatim.
            lTintData.mpColourCube = lpKeyframe->mpColourCube.Get();

            lpFrame->SetBloomData(lpKeyframe->mBloom, lfWeight);
            lpFrame->SetVignetteData(lpKeyframe->mVignette, lfWeight);
            lpFrame->SetTintData(lTintData, lfWeight);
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

// ---------------------------------------------------------------------------------------------
// The three helpers the X360 compiler inlined. DWARF BrnEnvironmentManager.h:228/:233/:238 makes
// them private members of EnvironmentManager; they touch no member state, and declaring them in
// the header would force it to #include SharedClasses/World/BrnEnvironmentTimeLine.h (group
// envdata's file), so they are file-local here. Promote them with that include.
// ---------------------------------------------------------------------------------------------
namespace
{
    // DWARF :228. Bracket lfTime in the location's ascending keyframe-time array and hand back
    // the two keyframes and their two weights. X360: inlined at 0x827D36BC-0x827D36FC and
    // 0x827D3700-0x827D3748 -- FindKeyframeInds on (mpfKeyframeTimes, muKeyframeCnt, lfTime),
    // then each returned index used to look up mppKeyframes.
    void FindKeyframes( Keyframe*& lrpKeyframeA, f32& lrfWeightA,
                        Keyframe*& lrpKeyframeB, f32& lrfWeightB,
                        const TimeLine::LocationData& lrLocation, f32 lfTime )
    {
        u32 luIndexA = 0u;
        u32 luIndexB = 0u;

        FindKeyframeInds( &luIndexA, &lrfWeightA, &luIndexB, &lrfWeightB,
                          lrLocation.mpfKeyframeTimes, lrLocation.muKeyframeCnt, lfTime );

        lrpKeyframeA = lrLocation.mppKeyframes[ luIndexA ];
        lrpKeyframeB = lrLocation.mppKeyframes[ luIndexB ];
    }

    // DWARF :233. X360: inlined at 0x827D39D0-0x827D39F8 -- `lwz r8, 8(entry); lwz r8, 0(r8)`.
    void FirstKeyframe( Keyframe*& lrpKeyframe, const TimeLine::LocationData& lrLocation )
    {
        lrpKeyframe = lrLocation.mppKeyframes[ 0 ];
    }

    // DWARF :238. X360: inlined at 0x827D3910-0x827D3968 -- `slwi r7, cnt, 2; add; lwz r8, -4(r8)`,
    // i.e. mppKeyframes[muKeyframeCnt - 1].
    void LastKeyframe( Keyframe*& lrpKeyframe, const TimeLine::LocationData& lrLocation )
    {
        lrpKeyframe = lrLocation.mppKeyframes[ lrLocation.muKeyframeCnt - 1u ];
    }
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
void EnvironmentManager::Update( f32 lfPlayerSpeed, BrnWorldIO::UpdateOutputBuffer* lpOutput,
                                 Vector3 lCameraPosition )
{
    lpOutput->LockForWrite();

    mCurrentCameraPosition = lCameraPosition;

    BrnEffects::EffectsEnvironmentInterface* const lpEffectsEnvironment =
        lpOutput->GetEffectsEnvironmentInterface();

    if ( meBlendMode == E_BLENDMODE_PAUSED )
    {
        // Paused: the clouds do not move, so the published wind is exactly zero
        // (flt_82001CC0 stored into all four lanes, 0x827D6374-0x827D6398).
        Vector2 lWindVelocity;
        lWindVelocity.mV.x = KF_ZERO;
        lWindVelocity.mV.y = KF_ZERO;
        lWindVelocity.mV.z = KF_ZERO;
        lWindVelocity.mV.w = KF_ZERO;
        lpEffectsEnvironment->SetWindVelocity( lWindVelocity );
    }
    else
    {
        const f32 lfAngleRadians = mClouds.GetDirectionAngle() * KF_DEGREES_TO_RADIANS;
        const f32 lfCosAngle     = std::cos( lfAngleRadians );
        const f32 lfSinAngle     = std::sin( lfAngleRadians );

        // The scale chain in the console's multiply order: trig * layer-0 speed, then the
        // clouds' per-frame delta, then the frame time step.
        const f32 lfLayerSpeed = mClouds.GetLayerSpeed( 0 );

        Vector3 lCloudStep;
        lCloudStep.mV.x = ( ( lfCosAngle * lfLayerSpeed ) * mfCloudDelta ) * mrTimeStep;
        lCloudStep.mV.y = ( ( lfSinAngle * lfLayerSpeed ) * mfCloudDelta ) * mrTimeStep;
        lCloudStep.mV.z = lCloudStep.mV.x;   // the vperm control repeats the COSINE in lanes z and w
        lCloudStep.mV.w = lCloudStep.mV.x;

        mCloud0Disp.mV.x += lCloudStep.mV.x;
        mCloud0Disp.mV.y += lCloudStep.mV.y;
        mCloud0Disp.mV.z += lCloudStep.mV.z;
        mCloud0Disp.mV.w += lCloudStep.mV.w;

        Vector2 lWindVelocity;
        lWindVelocity.mV.x = lCloudStep.mV.x / KF_CLOUD_WIND_DIVISOR;
        lWindVelocity.mV.y = lCloudStep.mV.y / KF_CLOUD_WIND_DIVISOR;
        lWindVelocity.mV.z = lCloudStep.mV.z / KF_CLOUD_WIND_DIVISOR;
        lWindVelocity.mV.w = lCloudStep.mV.w / KF_CLOUD_WIND_DIVISOR;
        lpEffectsEnvironment->SetWindVelocity( lWindVelocity );

        if ( mbJunkyardLightingSetup )
        {
            SetTimeOfDay_Seconds( KF_JUNKYARD_TIME_OF_DAY_SECONDS );
        }
    }

    lpOutput->UnlockForWrite();

    const bool lbBlendSetUp = SetupBlend( mBlendFrame, lfPlayerSpeed, lpOutput );
    if ( lbBlendSetUp )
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
bool EnvironmentManager::SetupBlend( BlendFrame& lrBlendFrame, f32 lfTimeStep,
                                     BrnWorldIO::UpdateOutputBuffer* lpOutput )
{
    u32 luRetries = 0u;

    for ( ;; )
    {
        switch ( meBlendMode )
        {
        case E_BLENDMODE_TIMEOFDAY:
            if ( mbOverrideSeason )
            {
                // DEBUG-ONLY ARM: Construct clears mbOverrideSeason and only the debug menu's
                // "Override season" toggle sets it.
                const TimeLine* const lpTimeLine =
                    ResourcePointerAssertThingy( maSeasonPtrs[ miCurrSeason ] );
                const TimeLine::LocationData& lrLocation =
                    lpTimeLine->mpLocationDatii[ maiLocations[ miCurrLocation ] ];

                // The "Keyframe to use" debug variable's menu range is re-set to
                // [1, keyframe count of the current location] every frame the override is on.
                // The stack handle holds the debug section until the end of this arm, across
                // the SetupTimeOfDayBlend call below.
                CgsDev::DebugInterface lDebugInterface;
                lDebugInterface.SetRange( &miOverrideKeyframe, 1,
                                          static_cast<s32>( lrLocation.muKeyframeCnt ) );

                mfTimeOfDay = lrLocation.mpfKeyframeTimes[ miOverrideKeyframe - 1 ];

                if ( miOverrideCurrentSeason != miOverrideNextSeason )
                {
                    CGS_ASSERT_AT( miOverrideNextSeason > 0, "miOverrideNextSeason > 0" , CGS_ARTIST_FILE, 1420);
                    CGS_ASSERT_AT( miOverrideNextSeason
                                    <= static_cast<s32>( mDictionaryPtr.GetMemoryResource()->muSeasonCnt ),
                                "miOverrideNextSeason <= (int32_t)((const Dictionary*)"
                                "mDictionaryPtr.GetMemoryResource())->muSeasonCnt" , CGS_ARTIST_FILE, 1421);
                    miOverrideCurrentSeason = miOverrideNextSeason;
                }
                else if ( SetupTimeOfDayBlend( lrBlendFrame, lpOutput, lfTimeStep ) )
                {
                    return true;
                }
            }
            else if ( SetupTimeOfDayBlend( lrBlendFrame, lpOutput, lfTimeStep ) )
            {
                return true;
            }

            meSetupSeasonsBlendStage = E_SETUPSEASONSBLEND_START;
            meBlendMode              = E_BLENDMODE_SEASONS;
            // FALL THROUGH -- the console drops straight into the seasons arm (0x827D51E8)
            // without re-reading meBlendMode.

        case E_BLENDMODE_SEASONS:
            if ( SetupSeasonsBlend( lrBlendFrame, lpOutput ) )
            {
                return true;
            }
            meBlendMode = E_BLENDMODE_TIMEOFDAY;
            break;

        case E_BLENDMODE_PAUSED:
            return false;

        case KI_BLENDMODE_TOOL:
            SetupUpdateFromToolBlend( lrBlendFrame );
            return true;

        default:
            break;
        }

        if ( luRetries++ >= 2u )
        {
            CGS_FAIL_AT( "Incorrect time keys fed to the environment manager" , CGS_ARTIST_FILE, 1455);
        }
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
bool EnvironmentManager::SetupTimeOfDayBlend( BlendFrame& lrBlendFrame,
                                              BrnWorldIO::UpdateOutputBuffer* lpOutput,
                                              f32 lfTimeStep )
{
    // The console passes this and never reads it (see the banner); named to keep the DWARF
    // signature honest.
    (void)lfTimeStep;

    if ( StreamOut( lpOutput ) )
    {
        StreamIn( lpOutput );
    }

    const f32 lfTimeOfDayDelta   = mfTimeOfDayDelta;
    const f32 lfAdvancedTimeOfDay = ( lfTimeOfDayDelta * mrTimeStep ) + mfTimeOfDay;

    mfTimeOfDay = lfAdvancedTimeOfDay;

    if ( lfAdvancedTimeOfDay < mfTimeOfDayLowerBound )
    {
        // REFLECT, not wrap: clamp to the bound and reverse the direction of time.
        mfTimeOfDay      = mfTimeOfDayLowerBound;
        mfTimeOfDayDelta = -lfTimeOfDayDelta;
    }
    else if ( lfAdvancedTimeOfDay > mfTimeOfDayUpperBound )
    {
        mfTimeOfDay      = mfTimeOfDayUpperBound;
        mfTimeOfDayDelta = -lfTimeOfDayDelta;
    }

    if ( mfTimeOfDayLowerBound > mfTimeOfDay || mfTimeOfDay > mfTimeOfDayUpperBound )
    {
        return false;
    }

    const TimeLine* const lpTimeLine = ResourcePointerAssertThingy( maSeasonPtrs[ miCurrSeason ] );

    const TimeLine::LocationData& lrLocationA =
        lpTimeLine->mpLocationDatii[ maiLocations[ miCurrLocation ] ];
    const TimeLine::LocationData& lrLocationB =
        lpTimeLine->mpLocationDatii[ maiLocations[ 1 - miCurrLocation ] ];

    FindKeyframes( lrBlendFrame.mapKeyframes[ 0 ], lrBlendFrame.mafWeights[ 0 ],
                   lrBlendFrame.mapKeyframes[ 1 ], lrBlendFrame.mafWeights[ 1 ],
                   lrLocationA, mfTimeOfDay );

    FindKeyframes( lrBlendFrame.mapKeyframes[ 2 ], lrBlendFrame.mafWeights[ 2 ],
                   lrBlendFrame.mapKeyframes[ 3 ], lrBlendFrame.mafWeights[ 3 ],
                   lrLocationB, mfTimeOfDay );

    lrBlendFrame.mafWeights[ 0 ] = ( KF_ONE - mfLocationBlend ) * lrBlendFrame.mafWeights[ 0 ];
    lrBlendFrame.mafWeights[ 1 ] = ( KF_ONE - mfLocationBlend ) * lrBlendFrame.mafWeights[ 1 ];
    lrBlendFrame.mafWeights[ 2 ] = mfLocationBlend * lrBlendFrame.mafWeights[ 2 ];
    lrBlendFrame.mafWeights[ 3 ] = mfLocationBlend * lrBlendFrame.mafWeights[ 3 ];

    return true;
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
bool EnvironmentManager::SetupSeasonsBlend( BlendFrame& lrBlendFrame,
                                            BrnWorldIO::UpdateOutputBuffer* lpOutput )
{
    const TimeLine* const lpCurrTimeLine =
        ResourcePointerAssertThingy( maSeasonPtrs[ miCurrSeason ] );
    const TimeLine*       lpNextTimeLine = lpCurrTimeLine;

    switch ( meSetupSeasonsBlendStage )
    {
    case E_SETUPSEASONSBLEND_START:
        mfSeasonBlend = KF_ZERO;
        // FALL THROUGH

    case E_SETUPSEASONSBLEND_WF_STREAMOUT:
        meSetupSeasonsBlendStage = E_SETUPSEASONSBLEND_WF_STREAMOUT;
        if ( !StreamOut( lpOutput ) )
        {
            break;
        }
        // FALL THROUGH

    case E_SETUPSEASONSBLEND_WF_STREAMIN:
        meSetupSeasonsBlendStage = E_SETUPSEASONSBLEND_WF_STREAMIN;
        if ( !StreamIn( lpOutput ) )
        {
            break;
        }
        // FALL THROUGH

    case E_SETUPSEASONSBLEND_BLEND:
        meSetupSeasonsBlendStage = E_SETUPSEASONSBLEND_BLEND;

        // The debug override drives the cross-fade straight to the end in one frame.
        mfSeasonBlend = mbOverrideSeason ? ( mfSeasonBlend + KF_ONE )
                                         : ( mfSeasonBlendDelta + mfSeasonBlend );

        if ( mfSeasonBlend > KF_ONE )
        {
            DiscardCurrSeason();
            miCurrSeason = 1 - miCurrSeason;

            if ( !mbOverrideSeason )
            {
                // The new season starts at the far end of the day, and time reverses --
                // this is the other half of SetupTimeOfDayBlend's reflection.
                mfTimeOfDay = ( mfTimeOfDayDelta > KF_ZERO ) ? mfTimeOfDayUpperBound
                                                             : mfTimeOfDayLowerBound;
            }
            mfTimeOfDayDelta = -mfTimeOfDayDelta;

            meSetupSeasonsBlendStage = E_SETUPSEASONSBLEND_DONE;
            return false;
        }

        lpNextTimeLine = ResourcePointerAssertThingy( maSeasonPtrs[ 1 - miCurrSeason ] );
        break;

    case E_SETUPSEASONSBLEND_DONE:
        meSetupSeasonsBlendStage = E_SETUPSEASONSBLEND_DONE;
        return false;

    default:
        break;
    }

    const TimeLine::LocationData* const lpCurrLocations = lpCurrTimeLine->mpLocationDatii;
    const TimeLine::LocationData* const lpNextLocations = lpNextTimeLine->mpLocationDatii;

    const s32 liLocationA = maiLocations[ miCurrLocation ];
    const s32 liLocationB = maiLocations[ 1 - miCurrLocation ];

    if ( mfTimeOfDayDelta > KF_ZERO )
    {
        LastKeyframe( lrBlendFrame.mapKeyframes[ 0 ], lpCurrLocations[ liLocationA ] );
        LastKeyframe( lrBlendFrame.mapKeyframes[ 1 ], lpNextLocations[ liLocationA ] );
        LastKeyframe( lrBlendFrame.mapKeyframes[ 2 ], lpCurrLocations[ liLocationB ] );
        LastKeyframe( lrBlendFrame.mapKeyframes[ 3 ], lpNextLocations[ liLocationB ] );
    }
    else
    {
        FirstKeyframe( lrBlendFrame.mapKeyframes[ 0 ], lpCurrLocations[ liLocationA ] );
        FirstKeyframe( lrBlendFrame.mapKeyframes[ 1 ], lpNextLocations[ liLocationA ] );
        FirstKeyframe( lrBlendFrame.mapKeyframes[ 2 ], lpCurrLocations[ liLocationB ] );
        FirstKeyframe( lrBlendFrame.mapKeyframes[ 3 ], lpNextLocations[ liLocationB ] );
    }

    lrBlendFrame.mafWeights[ 0 ] = ( KF_ONE - mfLocationBlend ) * ( KF_ONE - mfSeasonBlend );
    lrBlendFrame.mafWeights[ 1 ] = ( KF_ONE - mfLocationBlend ) * mfSeasonBlend;
    lrBlendFrame.mafWeights[ 2 ] = ( KF_ONE - mfSeasonBlend ) * mfLocationBlend;
    lrBlendFrame.mafWeights[ 3 ] = mfSeasonBlend * mfLocationBlend;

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
    // ---- Prepare's baked resource paths / ids (X360 rodata, verbatim) ----------------------
    // aPostfxColourcu  (Prepare @0x827D4A78)
    const char* const KAC_COLOUR_CUBE_DICTIONARY_BUNDLE = "PostFx/colourcubedictionary.bin";
    // aGamedbBurnout5_12 (Prepare @0x827D4B3C)
    const char* const KAC_DEFAULT_COLOUR_CUBE_RESOURCE =
        "gamedb://burnout5/Playground/PostFx/ColourCubeDictionary/rgb_colourcube.tga.ImageFile?ID=217407";
    // aEnvironmentset_0 (Prepare @0x827D4C2C) -- the console's backslash is kept verbatim.
    const char* const KAC_ENVIRONMENT_DICTIONARY_BUNDLE = "EnvironmentSettings\\Dictionary.Bundle";
    // off_82F307EC (Prepare @0x827D4E4C) -- the pointer the AsyncOp::Open call loads.
    const char* const KAC_JUNKYARD_LIGHTING_DATA_PATH = "ENVIRONMENTSETTINGS/JUNKYARDLIGHTING.DAT";
    // aDSeasonTxt / aR / aS (RequestNextSeason @0x827C4F08 / @0x827C4F00 / @0x827C4F28)
    const char* const KAC_SEASON_OVERRIDE_FILE = "d:\\Season.txt";

    // Pool ids -- X360 immediates (Prepare `li r6,0xA` / `li r6,0x10`, StreamIn/StreamOut `li r6,0x10`).
    const s32 KI_POOL_POSTFX      = 10;
    const s32 KI_POOL_ENVIRONMENT = 16;

    // Receiver-queue event ids (see the TU banner for both attestations).
    const s32 KI_EVENT_LOAD_BUNDLE_RESPONSE      = 2;
    const s32 KI_EVENT_UNLOAD_BUNDLE_RESPONSE    = 3;
    const s32 KI_EVENT_ACQUIRE_RESOURCE_RESPONSE = 4;

    // The pool request-queue tag an AcquireResourceRequest is posted under
    // (CgsModule::VariableEventQueue<4096,16>::AddEvent(..., 4, 24) in the X360).
    const s32 KI_REQUEST_ACQUIRE_RESOURCE = 4;

    // Prepare stage 7 builds the dictionary's resource name into a stack buffer and hashes it.
    // The console's slot spans to the top of the frame (Hex-Rays sizes it 384); the only writer,
    // Dictionary::BuildResourceName @0x827B03B8, memcpy's the 15-byte literal "ENV_DICTIONARY".
    // 128 == Dictionary::SeasonData::macResourceName, the sibling name buffer. FLAG: the exact
    // console array size is not attested, only that it is >= 15.
    const s32 KI_ENV_RESOURCE_NAME_MAX = 128;

    // The 3 * sizeof(Matrix44) the switch's shared not-finished tail clears (X360 `li r5, 0xC0`).
    const size_t KU_IRRADIANCE_MATRICES_BYTES = 192u;

    // ReadJunkyardLightingData's key-light elevation clamp. X360 rodata (DATA_DUMP.md):
    //   flt_820CBD70 = 3F7D2F1B = +0.989   (loaded @0x827BEC50 into f30)
    //   flt_820CBDB0 = BF7D2F1B = -0.989   (loaded @0x827BEC40 into f29)
    const f32 KF_JUNKYARD_MAX_KEY_LIGHT_Y =  0.98900002f;
    const f32 KF_JUNKYARD_MIN_KEY_LIGHT_Y = -0.98900002f;

    // The X360's shared "Prepare has not finished this frame" tail (def_827D4A14 @0x827D4FCC):
    //     memset(this + 0x700, 0, 0xC0);  return 0;
    // this+0x700 is mGlobalIrradianceManager and 0xC0 is exactly its maIrradianceMatrix[3]
    // (the array stops before mAverageIrradianceColour @+0xC0). GlobalIrradianceManager::Construct
    // has NO standalone export -- it is inlined here -- so this IS that Construct, and the
    // manager's three matrices are held at zero for every frame the environment is not yet
    // prepared. Written against the header's CURRENT opaque byte-array member.
    // (envconst re-typed +0x700 to `BrnWorld::GlobalIrradianceManager mGlobalIrradianceManager` in
    // this same wave, so the memset lands on the manager BY NAME -- the console's `li r5,0xC0 /
    // li r4,0 / addi r3,r31,0x700 / bl memset` @0x827D4FCC zeroes exactly the three 64-byte
    // irradiance matrices at the FRONT of that object, KU_IRRADIANCE_MATRICES_BYTES.)
    bool PrepareNotFinished(BrnWorld::GlobalIrradianceManager& lrGlobalIrradianceManager)
    {
        CGS_STATIC_ASSERT((KU_IRRADIANCE_MATRICES_BYTES <= sizeof(BrnWorld::GlobalIrradianceManager)),
                      "the console memsets 0xC0 bytes at +0x700 -- must stay inside the manager");
        memset(&lrGlobalIrradianceManager, 0, KU_IRRADIANCE_MATRICES_BYTES);
        return false;
    }

    // Read the type word of the receiver queue's first event. The X360 open-codes this as
    //     lwz r11, 0x14(this)   ; miStartOffset
    //     lwz r10, 0x08(this)   ; mpBuffer
    //     lwzx r11, r11, r10    ; *(mpBuffer + miStartOffset) == the record's [type] word
    // which is exactly BaseEventReceiverQueue::GetFirstEvent's return value.
    s32 FirstEventId(const CgsModule::BaseEventReceiverQueue& lrQueue)
    {
        const CgsModule::Event* lpEventData = 0;
        s32 liSize = 0;
        return lrQueue.GetFirstEvent(&lpEventData, &liSize);
    }

    // The first event's payload as an acquire reply, or null when the queue is empty / the reply
    // is not an acquire. (The console reads the payload at record+8 and the ResourceHandle pair at
    // payload+0x18; on the host the response is read BY NAME off
    // CgsResource::Events::AcquireResourceResponse -- see the report's note that the committed
    // response type is missing the console's echoed mResourceId, which is why the host offset of
    // the handle pair is 0x10 rather than 0x18. Producer and consumer are both host code using
    // the same names, so the pair still matches.)
    const CgsResource::Events::AcquireResourceResponse*
    FirstAcquireResponse(const CgsModule::BaseEventReceiverQueue& lrQueue)
    {
        const CgsModule::Event* lpEventData = 0;
        s32 liSize = 0;
        const s32 liType = lrQueue.GetFirstEvent(&lpEventData, &liSize);
        if (liType != KI_EVENT_ACQUIRE_RESOURCE_RESPONSE || lpEventData == 0)
            return 0;
        return reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEventData);
    }


   // 5 s at 60 Hz

    void EnvLogLine(const char* lpcLine)
    {
        if (CgsDev::Message::gxMessageFilterFlags & 1)
            *CgsDev::Log::gpDebugPrint << lpcLine;
    }
}




// ARTIST827D2EB0: unload the current season and its optional colour cubes.
bool EnvironmentManager::StreamOut(BrnWorldIO::UpdateOutputBuffer* lpOutput)
{
    switch (meStreamOutStage)
    {
    case E_STREAMOUT_START:
    case E_STREAMOUT_DISCARD_SEASON:
        meStreamOutStage = E_STREAMOUT_DISCARD_SEASON;
        {
            CgsResource::ResourcePtr<TimeLine> lEmpty;
            maSeasonPtrs[muStreamOutTarget] = lEmpty;
        }
    case E_STREAMOUT_UNLOAD_SEASON:
        meStreamOutStage = E_STREAMOUT_UNLOAD_SEASON;
        lpOutput->LockForWrite();
        miResourceCnt = 0;
        {
            const Dictionary::SeasonData& lrSeason = mDictionaryPtr.GetMemoryResource()->mpSeasonDatii[maiSeasons[muStreamOutTarget]];
            const s32 liEventId = miResourceCnt++;
            lpOutput->GetResourceRequestResourceInterface()->UnloadBundle(&mReceiverQueue, liEventId, KI_POOL_ENVIRONMENT, lrSeason.macBundle);
        }
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
    case E_STREAMOUT_WF_UNLOAD_SEASON:
        meStreamOutStage = E_STREAMOUT_WF_UNLOAD_SEASON;
        if (mReceiverQueue.GetLength() < miResourceCnt) return false;
        CGS_ASSERT(miResourceCnt <= 0 || (mReceiverQueue.GetLength() > 0 && FirstEventId(mReceiverQueue) == KI_EVENT_UNLOAD_BUNDLE_RESPONSE), "Invalid event id received\n");
    case E_STREAMOUT_UNLOAD_SEASON_COLOURCUBES:
        meStreamOutStage = E_STREAMOUT_UNLOAD_SEASON_COLOURCUBES;
        lpOutput->LockForWrite();
        miResourceCnt = 0;
        {
            const Dictionary::SeasonData& lrSeason = mDictionaryPtr.GetMemoryResource()->mpSeasonDatii[maiSeasons[muStreamOutTarget]];
            if (lrSeason.macColourCubesBundle[0])
            {
                const s32 liEventId = miResourceCnt++;
                lpOutput->GetResourceRequestResourceInterface()->UnloadBundle(&mReceiverQueue, liEventId, KI_POOL_ENVIRONMENT, lrSeason.macColourCubesBundle);
            }
        }
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
    case E_STREAMOUT_WF_UNLOAD_SEASON_COLOURCUBES:
        meStreamOutStage = E_STREAMOUT_WF_UNLOAD_SEASON_COLOURCUBES;
        if (mReceiverQueue.GetLength() < miResourceCnt) return false;
        CGS_ASSERT(miResourceCnt <= 0 || (mReceiverQueue.GetLength() > 0 && FirstEventId(mReceiverQueue) == KI_EVENT_UNLOAD_BUNDLE_RESPONSE), "Invalid event id received\n");
    case E_STREAMOUT_REQUEST_NEXT_SEASON:
        meStreamOutStage = E_STREAMOUT_REQUEST_NEXT_SEASON;
        RequestNextSeason();
    case E_STREAMOUT_DONE:
        meStreamOutStage = E_STREAMOUT_DONE;
        return true;
    default:
        return false;
    }
}

// ARTIST827D31E8: load colour cubes and the season bundle, then bind its timeline.
bool EnvironmentManager::StreamIn(BrnWorldIO::UpdateOutputBuffer* lpOutput)
{
    switch (meStreamInStage)
    {
    case E_STREAMIN_START:
    case E_STREAMIN_LOAD_SEASON_COLOURCUBES:
        meStreamInStage = E_STREAMIN_LOAD_SEASON_COLOURCUBES;
        lpOutput->LockForWrite();
        miResourceCnt = 0;
        {
            const Dictionary::SeasonData& lrSeason = mDictionaryPtr.GetMemoryResource()->mpSeasonDatii[maiSeasons[muStreamInTarget]];
            if (lrSeason.macColourCubesBundle[0])
            {
                const s32 liEventId = miResourceCnt++;
                lpOutput->GetResourceRequestResourceInterface()->LoadBundle(&mReceiverQueue, liEventId, KI_POOL_ENVIRONMENT, lrSeason.macColourCubesBundle, false);
            }
        }
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
    case E_STREAMIN_WF_LOAD_SEASON_COLOURCUBES:
        meStreamInStage = E_STREAMIN_WF_LOAD_SEASON_COLOURCUBES;
        if (mReceiverQueue.GetLength() < miResourceCnt) return false;
        CGS_ASSERT(miResourceCnt <= 0 || (mReceiverQueue.GetLength() > 0 && FirstEventId(mReceiverQueue) == KI_EVENT_LOAD_BUNDLE_RESPONSE), "Invalid event id received\n");
    case E_STREAMIN_LOAD_SEASON:
        meStreamInStage = E_STREAMIN_LOAD_SEASON;
        lpOutput->LockForWrite();
        miResourceCnt = 0;
        {
            const Dictionary::SeasonData& lrSeason = mDictionaryPtr.GetMemoryResource()->mpSeasonDatii[maiSeasons[muStreamInTarget]];
            const s32 liEventId = miResourceCnt++;
            lpOutput->GetResourceRequestResourceInterface()->LoadBundle(&mReceiverQueue, liEventId, KI_POOL_ENVIRONMENT, lrSeason.macBundle, false);
        }
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
    case E_STREAMIN_WF_LOAD_SEASON:
        meStreamInStage = E_STREAMIN_WF_LOAD_SEASON;
        if (mReceiverQueue.GetLength() < miResourceCnt) return false;
        CGS_ASSERT(miResourceCnt <= 0 || (mReceiverQueue.GetLength() > 0 && FirstEventId(mReceiverQueue) == KI_EVENT_LOAD_BUNDLE_RESPONSE), "Invalid event id received\n");
    case E_STREAMIN_ACQUIRE_SEASON:
        meStreamInStage = E_STREAMIN_ACQUIRE_SEASON;
        lpOutput->LockForWrite();
        miResourceCnt = 0;
        {
            const Dictionary::SeasonData& lrSeason = mDictionaryPtr.GetMemoryResource()->mpSeasonDatii[maiSeasons[muStreamInTarget]];
            CgsResource::Events::AcquireResourceRequest lRequest;
            lRequest.mpUser = &mReceiverQueue;
            lRequest.miEventId = miResourceCnt++;
            lRequest.miPoolId = KI_POOL_ENVIRONMENT;
            lRequest.mResourceId.SetHash(static_cast<u64>(static_cast<u32>(CgsResource::ID::HashString(reinterpret_cast<const u8*>(lrSeason.macResourceName)))));
            lpOutput->GetResourceRequestResourceInterface()->mRequestQueue.AddEvent(lRequest, KI_REQUEST_ACQUIRE_RESOURCE);
        }
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
    case E_STREAMIN_WF_ACQUIRE_SEASON:
        meStreamInStage = E_STREAMIN_WF_ACQUIRE_SEASON;
        if (mReceiverQueue.GetLength() < miResourceCnt) return false;
        {
            const CgsModule::Event* lpPayload = 0;
            s32 liSize = 0;
            const s32 liEvent = mReceiverQueue.GetFirstEvent(&lpPayload, &liSize);
            CGS_ASSERT(lpPayload != 0 && liEvent == KI_EVENT_ACQUIRE_RESOURCE_RESPONSE, "Invalid event id received\n");
            const CgsResource::Events::AcquireResourceResponse* lpResponse = reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>(lpPayload);
            CgsResource::ResourceHandle lHandle;
            lHandle = lpResponse->GetHandle();
            // DWARF CgsResourceIOEvents.h:816 GetHandle()
            maSeasonPtrs[muStreamInTarget] = lHandle;
        }
    case E_STREAMIN_DONE:
        meStreamInStage = E_STREAMIN_DONE;
        return true;
    default:
        return false;
    }
}

// ARTIST827D49A8: original asynchronous dependency and junkyard file state machine.
bool EnvironmentManager::Prepare(BrnWorldIO::UpdateOutputBuffer* lpOutput)
{
    switch (mePrepareStage)
    {
    case E_PREPARE_START:
    case E_PREPARE_LOAD_DEPENDENCIES:
        mePrepareStage = E_PREPARE_LOAD_DEPENDENCIES;
        mbJunkyardLightingSetup = false;
        mbOverrideKeyLightDirection = false;
        lpOutput->LockForWrite();
        miResourceCnt = 1;
        lpOutput->GetResourceRequestResourceInterface()->LoadBundle(&mReceiverQueue, 0, KI_POOL_POSTFX, KAC_COLOUR_CUBE_DICTIONARY_BUNDLE, false);
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
    case E_PREPARE_WF_LOAD_DEPENDENCIES:
        mePrepareStage = E_PREPARE_WF_LOAD_DEPENDENCIES;
        if (mReceiverQueue.GetLength() < miResourceCnt) return PrepareNotFinished(mGlobalIrradianceManager);
        CGS_ASSERT(mReceiverQueue.GetLength() > 0 && FirstEventId(mReceiverQueue) == KI_EVENT_LOAD_BUNDLE_RESPONSE, "Invalid event id received\n");
    case E_PREPARE_ACQUIRE_DEPENDENCIES:
        mePrepareStage = E_PREPARE_ACQUIRE_DEPENDENCIES;
        lpOutput->LockForWrite();
        miResourceCnt = 1;
        {
            CgsResource::Events::AcquireResourceRequest lRequest;
            lRequest.mpUser = &mReceiverQueue;
            lRequest.miEventId = 0;
            lRequest.miPoolId = KI_POOL_POSTFX;
            lRequest.mResourceId.SetHash(static_cast<u64>(static_cast<u32>(CgsResource::ID::HashString(reinterpret_cast<const u8*>(KAC_DEFAULT_COLOUR_CUBE_RESOURCE)))));
            lpOutput->GetResourceRequestResourceInterface()->mRequestQueue.AddEvent(lRequest, KI_REQUEST_ACQUIRE_RESOURCE);
        }
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
    case E_PREPARE_WF_ACQUIRE_DEPENDENCIES:
        mePrepareStage = E_PREPARE_WF_ACQUIRE_DEPENDENCIES;
        if (mReceiverQueue.GetLength() < miResourceCnt) return PrepareNotFinished(mGlobalIrradianceManager);
        {
            const CgsModule::Event* lpPayload = 0;
            s32 liSize = 0;
            const s32 liEvent = mReceiverQueue.GetFirstEvent(&lpPayload, &liSize);
            CGS_ASSERT(lpPayload != 0 && liEvent == KI_EVENT_ACQUIRE_RESOURCE_RESPONSE, "Invalid event id received\n");
            const CgsResource::Events::AcquireResourceResponse* lpResponse = reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>(lpPayload);
            CgsResource::ResourceHandle lHandle;
            lHandle = lpResponse->GetHandle();
            // DWARF CgsResourceIOEvents.h:816 GetHandle()
            mDefColourCubePtr = lHandle;
            mpDefTintData = mDefColourCubePtr.GetMemoryResource();
        }
    case E_PREPARE_LOAD_DICTIONARY:
        mePrepareStage = E_PREPARE_LOAD_DICTIONARY;
        lpOutput->LockForWrite();
        miResourceCnt = 1;
        lpOutput->GetResourceRequestResourceInterface()->LoadBundle(&mReceiverQueue, 0, KI_POOL_ENVIRONMENT, KAC_ENVIRONMENT_DICTIONARY_BUNDLE, false);
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
    case E_PREPARE_WF_LOAD_DICTIONARY:
        mePrepareStage = E_PREPARE_WF_LOAD_DICTIONARY;
        if (mReceiverQueue.GetLength() < miResourceCnt) return PrepareNotFinished(mGlobalIrradianceManager);
        CGS_ASSERT(mReceiverQueue.GetLength() > 0 && FirstEventId(mReceiverQueue) == KI_EVENT_LOAD_BUNDLE_RESPONSE, "Invalid event id received\n");
    case E_PREPARE_ACQUIRE_DICTIONARY:
        mePrepareStage = E_PREPARE_ACQUIRE_DICTIONARY;
        lpOutput->LockForWrite();
        {
            char lacResourceName[KI_ENV_RESOURCE_NAME_MAX];
            Dictionary::BuildResourceName(lacResourceName);
            miResourceCnt = 1;
            CgsResource::Events::AcquireResourceRequest lRequest;
            lRequest.mpUser = &mReceiverQueue;
            lRequest.miEventId = 0;
            lRequest.miPoolId = KI_POOL_ENVIRONMENT;
            lRequest.mResourceId.SetHash(static_cast<u64>(static_cast<u32>(CgsResource::ID::HashString(reinterpret_cast<const u8*>(lacResourceName)))));
            lpOutput->GetResourceRequestResourceInterface()->mRequestQueue.AddEvent(lRequest, KI_REQUEST_ACQUIRE_RESOURCE);
        }
        mReceiverQueue.Clear();
        lpOutput->UnlockForWrite();
    case E_PREPARE_WF_ACQUIRE_DICTIONARY:
        mePrepareStage = E_PREPARE_WF_ACQUIRE_DICTIONARY;
        if (mReceiverQueue.GetLength() < miResourceCnt) return PrepareNotFinished(mGlobalIrradianceManager);
        {
            const CgsModule::Event* lpPayload = 0;
            s32 liSize = 0;
            const s32 liEvent = mReceiverQueue.GetFirstEvent(&lpPayload, &liSize);
            CGS_ASSERT(lpPayload != 0 && liEvent == KI_EVENT_ACQUIRE_RESOURCE_RESPONSE, "Invalid event id received\n");
            const CgsResource::Events::AcquireResourceResponse* lpResponse = reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>(lpPayload);
            CgsResource::ResourceHandle lHandle;
            lHandle = lpResponse->GetHandle();
            // DWARF CgsResourceIOEvents.h:816 GetHandle()
            mDictionaryPtr = lHandle;
        }
    case E_PREPARE_STREAMIN:
        mePrepareStage = E_PREPARE_STREAMIN;
        maiSeasons[miCurrSeason] = miSeasonCurrentlyPlaying;
        if (mbOverrideSeason) maiSeasons[miCurrSeason] = miOverrideCurrentSeason - 1;
        meStreamInStage = E_STREAMIN_START;
        muStreamInTarget = static_cast<u8>(miCurrSeason);
    case E_PREPARE_WF_STREAMIN:
        mePrepareStage = E_PREPARE_WF_STREAMIN;
        if (!StreamIn(lpOutput)) return PrepareNotFinished(mGlobalIrradianceManager);
        RequestNextSeason();
    case E_PREPARE_OPEN_JUNKYARD_LIGHTING_DATA:
        mePrepareStage = E_PREPARE_OPEN_JUNKYARD_LIGHTING_DATA;
        mAsyncOp.Open(KAC_JUNKYARD_LIGHTING_DATA_PATH, 0, 0, 0, 0);
    case E_PREPARE_WF_OPEN_JUNKYARD_LIGHTING_DATA:
        mePrepareStage = E_PREPARE_WF_OPEN_JUNKYARD_LIGHTING_DATA;
        if (!mAsyncOp.GetStatus(EA::Thread::kTimeoutImmediate)) return PrepareNotFinished(mGlobalIrradianceManager);
        CGS_ASSERT(mAsyncOp.GetStatus(EA::Thread::kTimeoutImmediate) == 1, "mAsyncOp.GetStatus() == rw::core::filesys::AsyncOp::OPSTATUS_COMPLETE");
        mpFileHandle = static_cast<rw::core::filesys::Handle*>(mAsyncOp.GetResultHandle());
        CGS_ASSERT_AT(static_cast<u32>(rw::core::filesys::GetSize(mpFileHandle)) < K_JUNKYARD_LIGHTING_DATA_BUFFER_SIZE - 1, "(uint32_t)rw::core::filesys::GetSize(mpFileHandle) < K_JUNKYARD_LIGHTING_DATA_BUFFER_SIZE-1", CGS_ARTIST_FILE, 479);
    case E_PREPARE_READ_JUNKYARD_LIGHTING_DATA:
        mePrepareStage = E_PREPARE_READ_JUNKYARD_LIGHTING_DATA;
        mAsyncOp.Read(mpFileHandle, macJunkyardLightingBuffer, 0, K_JUNKYARD_LIGHTING_DATA_BUFFER_SIZE - 1, 0, 0, 0);
    case E_PREPARE_WF_READ_JUNKYARD_LIGHTING_DATA:
        mePrepareStage = E_PREPARE_WF_READ_JUNKYARD_LIGHTING_DATA;
        if (!mAsyncOp.GetStatus(EA::Thread::kTimeoutImmediate)) return PrepareNotFinished(mGlobalIrradianceManager);
        CGS_ASSERT(mAsyncOp.GetStatus(EA::Thread::kTimeoutImmediate) == 1, "mAsyncOp.GetStatus() == rw::core::filesys::AsyncOp::OPSTATUS_COMPLETE");
        {
            const u32 luSize = static_cast<u32>(mAsyncOp.GetResultSize());
            mAsyncOp.Close(mpFileHandle, 0, 0, 0);
            macJunkyardLightingBuffer[luSize] = '\0';
            ReadJunkyardLightingData(macJunkyardLightingBuffer, luSize);
            mfTimeOfDayLowerBound = KF_DEF_TIME_OF_DAY_LOWER_BOUND;
            mfTimeOfDayUpperBound = KF_DEF_TIME_OF_DAY_UPPER_BOUND;
        }
    case E_PREPARE_DONE:
        mePrepareStage = E_PREPARE_LOAD_DICTIONARY;
        meReleaseStage = E_RELEASE_START;
        return true;
    default:
        return PrepareNotFinished(mGlobalIrradianceManager);
    }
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

    const s32 liNextSlot = 1 - miCurrSeason;

    meStreamInStage  = E_STREAMIN_START;
    muStreamInTarget = static_cast<u8>( liNextSlot );

    const Dictionary* const lpDictionary = mDictionaryPtr.GetMemoryResource();

    // 1. the artist override file. (The console reads it with the C runtime, exactly like the
    // committed SetupUpdateFromToolBlend reads d:\LightSetup.txt; on PC the open simply fails.)
    std::FILE* const lpSeasonFile = std::fopen( KAC_SEASON_OVERRIDE_FILE, "r" );
    if ( lpSeasonFile != 0 )
    {
        char lacSeasonName[ KI_ENV_RESOURCE_NAME_MAX ];
        lacSeasonName[ 0 ] = '\0';
        std::fscanf( lpSeasonFile, "%s", lacSeasonName );

        const s32 liSeasonCnt = static_cast<s32>( lpDictionary->muSeasonCnt );
        for ( s32 liSeason = 0; liSeason < liSeasonCnt; ++liSeason )
        {
            if ( strcmp( lacSeasonName,
                         lpDictionary->mpSeasonDatii[ liSeason ].macResourceName ) == 0 )
            {
                maiSeasons[ liNextSlot ] = liSeason;
                std::fclose( lpSeasonFile );
                return;
            }
        }
        std::fclose( lpSeasonFile );
    }

    // 2. the debug var.
    if ( mbOverrideSeason )
    {
        miSeasonCurrentlyPlaying = miOverrideNextSeason;
    }
    // 3. the shipped path: advance and wrap.
    else
    {
        miSeasonCurrentlyPlaying =
            static_cast<s32>( static_cast<u32>( miSeasonCurrentlyPlaying + 1 ) %
                              lpDictionary->muSeasonCnt );
    }
    maiSeasons[ liNextSlot ] = miSeasonCurrentlyPlaying;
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
    muNumJunkyardLightingSetupsLoaded = 0u;

    s32  liComponent      = 0;       // r21  the {x,y,z} index inside the current vector
    bool lbInsideBraces   = false;   // r22
    bool lbInsideComment  = false;   // r20
    bool lbReadANumber    = false;   // r27
    bool lbExpectPosition = true;    // r25  (initialised to 1 -- the FIRST '}' is the position)

    Vector3 lVector; // ARTIST leaves the parser stack vector uninitialized.

    for ( u32 luIndex = 0u; luIndex < luSize; ++luIndex )
    {
        const char lcChar = lpcBuffer[ luIndex ];

        if ( lbInsideComment )
        {
            if ( lcChar == '\n' )
                lbInsideComment = false;
            continue;
        }

        if ( lcChar == '#' )
        {
            lbInsideComment = true;
            continue;
        }

        if ( !lbInsideBraces )
        {
            if ( lcChar == '{' )
            {
                lbInsideBraces = true;
                liComponent    = 0;
                lbReadANumber  = false;
            }
            continue;
        }

        if ( lcChar == ',' )
        {
            ++liComponent;
            CGS_ASSERT( liComponent < 3, "Error parsing junkyard lighting data" );
            CGS_ASSERT( lbReadANumber,   "Error parsing junkyard lighting data" );
            lbReadANumber = false;
            continue;
        }

        if ( lcChar == '}' )
        {
            CGS_ASSERT( lbReadANumber,     "Error parsing junkyard lighting data" );
            CGS_ASSERT( liComponent == 2,  "Error parsing junkyard lighting data" );
            lbInsideBraces = false;

            if ( lbExpectPosition )
            {
                maJunkyardLighting[ muNumJunkyardLightingSetupsLoaded ].mJunkyardPosition = lVector;
                lbExpectPosition = false;
            }
            else
            {
                // Normalise (X360: vmsum3fp128 + vrsqrtefp with two Newton-Raphson refinements,
                // lowered here to the equivalent scalar reciprocal square root).
                const f32 lfLengthSquared =
                    ( lVector.mV.x * lVector.mV.x ) + ( lVector.mV.y * lVector.mV.y ) + ( lVector.mV.z * lVector.mV.z );
                const f32 lfInverseLength = 1.0f / sqrtf( lfLengthSquared );

                Vector3 lDirection;
                lDirection.mV.x = lVector.mV.x * lfInverseLength;
                lDirection.mV.y = lVector.mV.y * lfInverseLength;
                lDirection.mV.z = lVector.mV.z * lfInverseLength;
                lDirection.mV.w = lVector.mV.w * lfInverseLength;

                // Clamp the ELEVATION only (component 1), so a straight-down key light still casts
                // a shadow. X360: vspltw v13, v0, 1 then the two vcmpgtfp./vsel pairs.
                if ( lDirection.mV.y > KF_JUNKYARD_MAX_KEY_LIGHT_Y )
                    lDirection.mV.y = KF_JUNKYARD_MAX_KEY_LIGHT_Y;
                else if ( lDirection.mV.y < KF_JUNKYARD_MIN_KEY_LIGHT_Y )
                    lDirection.mV.y = KF_JUNKYARD_MIN_KEY_LIGHT_Y;

                maJunkyardLighting[ muNumJunkyardLightingSetupsLoaded ].mKeyLightDirection = lDirection;

                ++muNumJunkyardLightingSetupsLoaded;
                CGS_ASSERT_AT( muNumJunkyardLightingSetupsLoaded < KU_MAX_JUNKYARD_LIGHTING_SETUPS,
                            "muNumJunkyardLightingSetupsLoaded < KU_MAX_NUM_JUNKYARDS" , CGS_ARTIST_FILE, 1938);

                lbExpectPosition = true;
            }
            continue;
        }

        // A number. strtod consumes it and reports where it stopped; the loop resumes at the
        // character AFTER the number (X360: `v12 = liFloatLength + v12 - 1` then the ++).
        char* lpcEnd = 0;
        const f32 lfValue = static_cast<f32>( strtod( &lpcBuffer[ luIndex ], &lpcEnd ) );

        CGS_ASSERT( lpcEnd != &lpcBuffer[ luIndex ], "Error parsing junkyard lighting data" );
        lbReadANumber = true;

        const s32 liFloatLength = static_cast<s32>( lpcEnd - &lpcBuffer[ luIndex ] );
        CGS_ASSERT_AT( liFloatLength > 0, "liFloatLength > 0" , CGS_ARTIST_FILE, 1951);

        ( &lVector.mV.x )[ liComponent ] = lfValue;
        luIndex += static_cast<u32>( liFloatLength - 1 );
    }
}

}
}

#undef CGS_ARTIST_FILE
