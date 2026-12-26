#include "GameSource/World/ShadowMap/BrnShadowMap.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"                 // CGS_ASSERT
#include "SDKs/EATech/include/rw/math/vpu/matrix44.h"            // rw::math::vpu::Mult / operator* of Matrix44 and Vector4
#include "rw/math/vpu/matrix44affine_operation.h"                 // rw::math::vpu::TransformVector / Inverse of Matrix44Affine
#include "SDKs/EATech/include/rw/math/vpu/constants.h"           // rw::math::vpu::GetVecFloat_Zero (CalcLodDistanceModifier)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"            // CgsCore::SnPrintf (Construct's per-CSM debug paths)
#include "GameShared/GameClasses/Numeric/CgsBranchlessOperations.h" // CgsNumeric::Min (CalcOptimisedLod)
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h" // Construct's debug-variable registration
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"     // ShadowMap debug visualization
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsTypes.h"           // CgsDev::DebugUI::StringList (type options)
#include "GameShared/GameClasses/Graphics/CgsShaderConstants.h"    // ShaderConstantTable (SetConstantsForEnvmap)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameSource/Director/Camera/Utils/CameraUtils.h"           // BrnDirector::Camera::Utils::CreateLookAt
#include <algorithm> // std::sort (ComputeOptimalViewVolume's candidate-plane ordering)
#include <cmath>     // std::sqrt/sin/cos (the vrsqrtefp + 2x NR chains, de-optimised exact)
#include <cstring>   // memcpy (the 128-byte frustum copies)
#include <xtl.h>
#include <xboxmath.h>

// ============================================================================
// GameSource/Unity/../World/ShadowMap/BrnShadowMap.cpp
//
// BrnWorld::ShadowMap -- the shadow-map manager (see BrnShadowMap.h). Bodied
// functions of the 7-function class TU:
//
//   CalcOptimisedLod          @ 0x827B42E8  (pure scalar int)
//   CalcLodDistanceModifier   @ 0x827B43A8  (trivial branch + splat)
//   ComputeTSMMatrix          @ 0x827BFF58  (wave-2 dedicated VMX pass -- the
//                                            trapezoidal-shadow-map best-fit solve)
//   Construct                 @ 0x827B43E8
//   CalculateShadowMapCameras @ 0x827DA820
//   ComputeBoundingBoxMatrix  @ 0x827D91B0
//   ComputeOptimalViewVolume  @ 0x827D8980
//   DebugRender               @ 0x827C1BB8 (ARTIST line/cross/text visualization)
//
// ============================================================================

// The global runtime shader-constant register (X360 symbol mShaderConstantTable;
// same per-TU extern idiom as BrnWorldModule.cpp -- the defining home lands with
// the shader TU). SetConstantsForEnvmap stages c15/c16 through it.
namespace CgsGraphics { extern ::ShaderConstantTable mShaderConstantTable; }

namespace BrnWorld
{

    // Native vector construction for scalar call sites. Vector3's float3
    // constructor clears W, so the four-lane form uses the raw register ctor.
    static __forceinline Vector4 MakeShadowVector4(f32 x, f32 y, f32 z, f32 w)
    {
        return Vector4(x, y, z, w);
    }

    static Matrix44 MakeShadowMatrix(const Vector4& x, const Vector4& y,
                                     const Vector4& z, const Vector4& w)
    {
        Matrix44 value;
        value.xAxis = x;
        value.yAxis = y;
        value.zAxis = z;
        value.wAxis = w;
        return value;
    }

    // BrnShadowMap.cpp:356 (DWARF). The point of line A where it crosses line B in the XY plane, with w == 1 (ARTIST expands it at
    // 0x827D9A08..0x827D9BC0 and 0x827C05E8..0x827C07E0).
    static inline Vector4 _LineIntersection2d(Vector3::InParam lLineAStart, Vector3::InParam lLineAVec,
                                              Vector3::InParam lLineBStart, Vector3::InParam lLineBVec)
    {
        const Vector3 lAStartMinusBStart = lLineAStart - lLineBStart;          // :358
        const VecFloat lUa = (lLineBVec.GetX() * lAStartMinusBStart.GetY() - lLineBVec.GetY() * lAStartMinusBStart.GetX())
                           / (lLineBVec.GetY() * lLineAVec.GetX() - lLineBVec.GetX() * lLineAVec.GetY());   // :363
        return Vector4(lLineAStart + lLineAVec * lUa, rw::math::vpu::GetVecFloat_One());
    }

    // BrnShadowMap.cpp:373-374 (DWARF). Per-shadow-map-slot LOD tuning tables, indexed by
    // muCurrentShadowMap (0..KU_NUM_SHADOW_MAPS-1). Non-const: debug-tunable at runtime.
    // Recovered from the X360 ARTIST .data image.
    s32 KA_SHADOWMAP_LOD_MODIFIER[KU_NUM_SHADOW_MAPS]          = { 1, 1, 2 };             // X360 dword_82F30D14 @0x82F30D14
    f32 KA_SHADOWMAP_LOD_DISTANCE_MODIFIER[KU_NUM_SHADOW_MAPS] = { 50.0f, 50.0f, 75.0f }; // X360 unk_82F30D20 @0x82F30D20

    // BrnShadowMap.cpp:378-379 (DWARF). Debug-toggleable optimisation gates; both shipped
    // disabled, so the two functions below take their early-out paths in retail.
    bool sbOptimiseShadowLods         = false; // X360 byte_8300E120 @0x8300E120 (shipped 0x00)
    bool sbOptimiseShadowLodDistances = false; // X360 byte_8300E121 @0x8300E121 (shipped 0x00)

    // BrnShadowMap.cpp / BrnShadowMap.h:170, X360 0x827B42E8.
    //
    // If shadow-LOD optimisation is disabled, pass the lower-detail request through
    // unchanged (matches leHigherDetailState's early `return a2`). Otherwise, offset the
    // higher-detail state by the current shadow map's configured LOD modifier and clamp
    // the result to no more detailed than leHigherDetailState via the branchless
    // CgsNumeric::Min (the X360 inlines CgsBranchlessOperations.h's Min here, complete
    // with its CGS_ASSERT against the branchy reference -- reproduced by calling the
    // shared inline rather than re-deriving the sign-mask trick locally).
    CgsGraphics::Model::State ShadowMap::CalcOptimisedLod(CgsGraphics::Model::State leLowerDetailState,
                                                            CgsGraphics::Model::State leHigherDetailState)
    {
        if (!sbOptimiseShadowLods)
        {
            return leLowerDetailState;
        }

        const s32 liOffsetState = KA_SHADOWMAP_LOD_MODIFIER[muCurrentShadowMap] + static_cast<s32>(leLowerDetailState);

        // rw::core::stdc::Min(leHigherDetailState, liOffsetState) -- inlined branchless,
        // asserts at CgsBranchlessOperations.h:62 (fires via CgsNumeric::Min itself).
        return static_cast<CgsGraphics::Model::State>(
            CgsNumeric::Min(static_cast<s32>(leHigherDetailState), liOffsetState));
    }

    // BrnShadowMap.cpp / BrnShadowMap.h:173, X360 0x827B43A8.
    //
    // Returns the broadcast VecFloat LOD-distance modifier for the current shadow map slot
    // while the shadow-LOD-distance optimisation is enabled; an all-zero VecFloat
    // otherwise. Recovered from the asm's vspltisw/lvlx+vspltw idiom: `vspltisw v0,0` is a
    // zero broadcast, and `lvlx v0,r10,r11 ; vspltw v0,v0,0` loads
    // KA_SHADOWMAP_LOD_DISTANCE_MODIFIER[muCurrentShadowMap] and splats lane 0 across all
    // four lanes of the returned VecFloat -- i.e. `VecFloat(scalar)` construction.
    VecFloat ShadowMap::CalcLodDistanceModifier()
    {
        // DWARF (BrnShadowMap.cpp:251 hints) calls GetVecFloat_Zero and VecFloat(const float&): the
        // zero is vspltisw (0x827B43B8) and the table entry is splatted straight from memory (lvlx
        // off the table, 0x827B43D4), no float local.
        if (!sbOptimiseShadowLodDistances)
        {
            return rw::math::vpu::GetVecFloat_Zero();
        }

        return VecFloat(KA_SHADOWMAP_LOD_DISTANCE_MODIFIER[muCurrentShadowMap]);
    }

    // ========================================================================
    // Construct-time configuration constants (DWARF globals block, BrnShadowMap.cpp
    // :7..:61 -- names are the DWARF ground truth). The SCALAR values are recovered
    // from the X360 Construct asm (the pseudocode resolves the float immediates);
    // the per-slot ARRAYS are BYTE-DUMPED from the ARTIST .rdata image
    // (0x820CA81C..0x820CA8A4, big-endian, via ida_bytes.get_bytes on
    // BURNOUT_X360_ARTIST.XEX.i64 -- 2026-08-12). They were previously carried as
    // "not recovered" zeros, which silently degenerated every shadow camera.
    // ========================================================================
    const BrnWorld::ShadowMapType KA_SHADOWMAPTYPE[KU_NUM_SHADOW_MAPS] =         // dword_820CA81C: 2, 2, 2
        { E_SHADOWMAP_TYPE_BOUNDINGBOX, E_SHADOWMAP_TYPE_BOUNDINGBOX, E_SHADOWMAP_TYPE_BOUNDINGBOX };
    const CgsDev::DebugUI::StringList KA_SHADOWMAP_TYPE_OPTIONS[5] =
    {
        { 0, "Ortho"       },   // 0x820CA828 -> 0x820CA0C8
        { 1, "TSM"         },   // 0x820CA830 -> 0x820CA0C4
        { 2, "BoundingBox" },   // 0x820CA838 -> 0x820CA0B8
        { 3, "Cached"      },   // 0x820CA840 -> 0x820CA0B0
        { 0, 0             },   // 0x820CA848 -- the terminator record
    };

    const f32 KF_SHADOWMAP_NEAR_PLANE_OFFSET = -450.0f;  // flt_820CA850 (@0x827B4468 -> +0x14D0)
    const f32 KF_SHADOWMAP_FAR_PLANE_OFFSET  = 650.0f;   // flt_820CA854 (@0x827B4488 -> +0x14D4)
    const f32 KF_SHADOWMAP_EYE_OFFSET        = 450.0f;   // flt_820CA858 (@0x827B4490 -> +0x14D8)
    const f32 KF_FADE_START_DISTANCE         = 30.0f;    // @0x827B468C -> +0x14F0
    const f32 KF_SHADOWMAP_FADE_TO_VALUE     = 0.825f;   // @0x827B46A8 -> +0x1518
    const f32 KF_DYNAMIC_FAR_CLIP_OFFSET     = 10.0f;    // @0x827B46A4 -> +0x1514
    const f32 KF_VARIABLE_BIAS_MIN           = 0.51f;    // 0x3F028F5C  -> +0x1520
    const f32 KF_BIAS_FRUSTUM_LENGTH         = 500.0f;   // @0x827B46C0 -> +0x1524

    // .rdata DUMP 2026-08-12 (0x820CA81C..0x820CA8A4, big-endian). All three
    // cascades ship as BOUNDINGBOX (2), NOT ortho -- i.e. it is
    // ComputeBoundingBoxMatrix / ComputeOptimalViewVolume that run in retail, and
    // the ortho branch of CalculateShadowMapCameras is dead. The three-cascade
    // split is 0..10.5 / 10.5..34 / 34..120 metres.
    const f32 KAF_ORTHO_SCALE[KU_NUM_SHADOW_MAPS]                        = {  7.0f, 30.0f, 120.0f }; // flt_820CA870 (dumped)
    const f32 KAF_CENTRE_AT_OFFSET[KU_NUM_SHADOW_MAPS]                   = {  7.5f, 30.0f, 120.0f }; // flt_820CA87C (dumped)
    const f32 KF_SHADOW_CAM_WORLD_Y_OFFSET                               = 0.0f;                     // :88, 0x82001CC0 (0x827DA8F0)
    const f32 KAF_SHADOWMAP_SUBSET_FRUSTUM_NEAR_CLIP[KU_NUM_SHADOW_MAPS] = {  0.0f, 10.5f,  34.0f }; // flt_820CA88C (dumped)
    const f32 KAF_SHADOWMAP_SUBSET_FRUSTUM_FAR_CLIP[KU_NUM_SHADOW_MAPS]  = { 10.5f, 34.0f, 120.0f }; // flt_820CA898 (dumped)

    // ========================================================================
    // BrnWorld::ShadowMap::Construct @ 0x827B43E8
    //
    // Initialise the shadow-map manager: seed the render toggles, the per-slot
    // configuration (ortho scale / centre-at offset / type / enabled + the
    // cached-matrix identity), the TSM sub-frustum table, the fade/bias tuning
    // scalars, then register the whole debug-variable surface under
    // "World\ShadowMap" (the CgsDev::DebugInterface automatic-handle idiom --
    // the X360 inlines the manager assert + critical-section enter/leave that
    // the committed DebugInterface default ctor / scope-exit models; same
    // rendering as WorldEntityModule::Construct @0x82302398).
    //
    // Every store below is asm-attested (r28 == 0 / r11 == 1 byte stores; the
    // float immediates resolved by the dossier pseudocode). Notably NOT
    // initialised by this body: muCurrentShadowMap (+0x14F4), mpTextureState /
    // mTextureStateParams / mTextureStateResource, mfNDotLFallOffCutoffWorld /
    // mfNDotLFallOffScaleWorld, and the camera/frustum aggregates themselves.
    // ========================================================================
    void ShadowMap::Construct()
    {
        mfShadowMapNearPlane            = KF_SHADOWMAP_NEAR_PLANE_OFFSET;      // :419
        mfShadowMapFarPlane             = KF_SHADOWMAP_FAR_PLANE_OFFSET;
        mfEyeOffset                     = KF_SHADOWMAP_EYE_OFFSET;
        mbRenderShadowMapView           = true;                                // :422
        mbRenderWorldIntoShadowMap      = true;
        mbRenderRaceCarsIntoShadowMap   = true;
        mbRenderTrafficIntoShadowMap    = false;                               // :428
        mbRenderMultipleShadowMaps      = true;                                // :430
        mbRenderPropsIntoShadowMap      = true;
        mbRenderPropsNearOnly           = false;                               // :433
        mbRenderTrafficNearOnly         = false;
        mbRenderRaceCarsNearOnly        = false;
        mShadowMapFocusPoint            = Vector3(0.0f, 0.0f, 0.0f);           // :437
        mbRenderingShadowMap            = false;                               // :439
        mbUseZOnlyRenderingPath         = true;
        mbOptimiseForIdealAspectRatio   = true;                                // :442
        mfIdealAspectRatio              = 2.0f /* 0x82001D9C */;
        mbShowLightFrustumInDebugRender = false;                               // :444

        for (u32 luI = 0; luI < KU_NUM_SHADOW_MAPS; ++luI)                     // :446
        {
            mafShadowMapOrthoScale[luI] = KAF_ORTHO_SCALE[luI];                // :448
            mafShadowMapAtOffset[luI]   = KAF_CENTRE_AT_OFFSET[luI];
            maShadowMapTypes[luI]       = KA_SHADOWMAPTYPE[luI];
            mabMapEnabled[luI]          = true;

            maCachedMatrix[luI].SetIdentity();                                 // the affine identity, with a zero fourth row
        }

        mbUpdateDebugRender = true;                                   // stb r11, 0x1501
        mbUpdateTsmCamera   = true;                                   // stb r11, 0x1502
        mCachedOffsetWorld.Set(0.0f, 0.0f, 0.0f);                     // stvx128 zero @+0x940

        // ---- TSM sub-frustum table (loop @0x827B4638..0x827B465C) -----------
        for (u32 luI = 0; luI < KU_NUM_SHADOW_MAPS; ++luI)
        {
            maTsmBBInfo[luI].mfNearClip      = KAF_SHADOWMAP_SUBSET_FRUSTUM_NEAR_CLIP[luI]; // stfs -4(r10)
            maTsmBBInfo[luI].mfFarClip       = KAF_SHADOWMAP_SUBSET_FRUSTUM_FAR_CLIP[luI];  // stfs 0(r10)
            maTsmBBInfo[luI].mbInvertCullMode = true;               // stb r11, 0x23C(r10)
            maTsmBBInfo[luI].mfTsmSlideBack  = -0.6f;               // flt_820BC9D4, stfs 0x30C(r10)
            maTsmBBInfo[luI].mbDebugRender   = false;               // stb r28, 0x310(r10)
        }

        mbPreferShortAndFatProjection = true;                         // stb r11, 0x1503
        mbDynamicFarClipPlane         = false;                        // stb r28, 0x151C
        mfFadeStartDistance           = KF_FADE_START_DISTANCE;       // stfs 0x14F0
        mfDynamicFarClipOffset        = KF_DYNAMIC_FAR_CLIP_OFFSET;   // stfs 0x1514
        mfShadowFadeToValue           = KF_SHADOWMAP_FADE_TO_VALUE;   // stfs 0x1518
        mfVariableBiasMin             = KF_VARIABLE_BIAS_MIN;         // stw 0x3F028F5C -> 0x1520
        mfBiasFrustumLength           = KF_BIAS_FRUSTUM_LENGTH;       // stfs 0x1524

        // ---- debug-variable registration (0x827B46CC..0x827B4938) -----------
        // The automatic DebugInterface handle = the inlined DebugManager
        // singleton-assert + DebugCriticalSection Enter/Leave pair.
        {
            CgsDev::DebugInterface lDebugInterface;
            char lacShadowMapName[64];                                         // :501

            lDebugInterface.RegisterVariable( &mbUseZOnlyRenderingPath,      "World\\ShadowMap", "Z-only rendering" );
            lDebugInterface.RegisterVariable( &mbRenderShadowMapView,        "World\\ShadowMap", "Render Shadow map" );
            lDebugInterface.RegisterVariable( &mbRenderWorldIntoShadowMap,   "World\\ShadowMap", "Cast shadows from world" );
            lDebugInterface.RegisterVariable( &mbRenderRaceCarsIntoShadowMap,"World\\ShadowMap", "Cast shadows from cars" );
            lDebugInterface.RegisterVariable( &mbRenderTrafficIntoShadowMap, "World\\ShadowMap", "Cast shadows from traffic" );
            lDebugInterface.RegisterVariable( &mbRenderPropsIntoShadowMap,   "World\\ShadowMap", "Cast shadows from props" );
            lDebugInterface.RegisterVariable( &mfFadeStartDistance,          "World\\ShadowMap", "Fade start distance" );
            lDebugInterface.RegisterVariable( &mbRenderMultipleShadowMaps,   "World\\ShadowMap", "Render multiple shadow maps (CSM)" );

            for (u32 luI = 0; luI < KU_NUM_SHADOW_MAPS; ++luI)
            {
                CgsCore::SnPrintf( lacShadowMapName, 63, "World\\ShadowMap\\CSM %d", luI );
                lDebugInterface.RegisterVariable( &mafShadowMapAtOffset[luI],   lacShadowMapName, "Offset" );
                lDebugInterface.RegisterVariable( &mafShadowMapOrthoScale[luI], lacShadowMapName, "Scale" );
                lDebugInterface.RegisterVariable( &mabMapEnabled[luI],          lacShadowMapName, "Enabled" );
            }

            lDebugInterface.RegisterVariable( &mfShadowMapNearPlane, "World\\ShadowMap", "Near plane offset" );
            lDebugInterface.SetStep( &mfShadowMapNearPlane, 1.0f );
            lDebugInterface.RegisterVariable( &mfShadowMapFarPlane, "World\\ShadowMap", "Far plane offset" );
            lDebugInterface.SetStep( &mfShadowMapFarPlane, 5.0f );
            lDebugInterface.RegisterVariable( &mbDynamicFarClipPlane,  "World\\ShadowMap", "Dynamic far clip plane" );
            lDebugInterface.RegisterVariable( &mfDynamicFarClipOffset, "World\\ShadowMap", "Dynamic far clip offset" );
            lDebugInterface.RegisterVariable( &mfEyeOffset, "World\\ShadowMap", "Eye offset" );
            lDebugInterface.SetStep( &mfEyeOffset, 5.0f );
            lDebugInterface.RegisterVariable( &mbRenderRaceCarsNearOnly, "World\\ShadowMap", "RaceCars Near Shadowmap Only" );
            lDebugInterface.RegisterVariable( &mbRenderTrafficNearOnly,  "World\\ShadowMap", "Traffic Near Shadowmap Only" );
            lDebugInterface.RegisterVariable( &mbRenderPropsNearOnly,    "World\\ShadowMap", "Props Near Shadowmap Only" );
            lDebugInterface.RegisterVariable( &mfVariableBiasMin, "World\\ShadowMap", "Variable bias min" );
            lDebugInterface.SetStep( &mfVariableBiasMin, 0.05f );
            lDebugInterface.RegisterVariable( &mfBiasFrustumLength, "World\\ShadowMap", "Bias frustum length" );
            lDebugInterface.SetStep( &mfBiasFrustumLength, 10.0f );
            lDebugInterface.RegisterVariable( &mbUpdateDebugRender,          "World\\ShadowMap\\BB,TSM", "Update DebugRender" );
            lDebugInterface.RegisterVariable( &mbUpdateTsmCamera,            "World\\ShadowMap\\BB,TSM", "Update TSM Camera" );
            lDebugInterface.RegisterVariable( &mbPreferShortAndFatProjection,"World\\ShadowMap\\BB,TSM", "Prefer short and fat projection" );
            lDebugInterface.RegisterVariable( &mbOptimiseForIdealAspectRatio,"World\\ShadowMap\\BB,TSM", "Optimise for ideal aspect ratio" );
            lDebugInterface.RegisterVariable( &mfIdealAspectRatio, "World\\ShadowMap\\BB,TSM", "Ideal aspect ratio" );
            lDebugInterface.SetStep( &mfIdealAspectRatio, 0.1f );
            lDebugInterface.RegisterVariable( &mfShadowFadeToValue, "World\\ShadowMap", "Fade to value" );
            lDebugInterface.SetStep( &mfShadowFadeToValue, 0.025f );
            lDebugInterface.SetRange( &mfShadowFadeToValue, 0.0f, 1.0f );
            lDebugInterface.RegisterVariable( &mbShowLightFrustumInDebugRender, "World\\ShadowMap\\BB,TSM", "Show light frustum (DR)" );

            s32* lpuShadowMapTypes = reinterpret_cast<s32*>( maShadowMapTypes );   // :552; the overload takes the 4-byte enum as an s32 (0x8282E3B8)
            for (u32 luI = 0; luI < KU_NUM_SHADOW_MAPS; ++luI)                 // :553
            {
                CgsCore::SnPrintf( lacShadowMapName, 63, "World\\ShadowMap\\BB,TSM\\CSM %d", luI );
                lDebugInterface.RegisterVariable( &lpuShadowMapTypes[luI], lacShadowMapName, "Type" );
                lDebugInterface.SetOptions( &lpuShadowMapTypes[luI], KA_SHADOWMAP_TYPE_OPTIONS );
                lDebugInterface.RegisterVariable( &maTsmBBInfo[luI].mfFarClip,  lacShadowMapName, "Subfrustum Far Clip" );
                lDebugInterface.RegisterVariable( &maTsmBBInfo[luI].mfNearClip, lacShadowMapName, "Subfrustum Near Clip" );
                lDebugInterface.RegisterVariable( &maTsmBBInfo[luI].mbInvertCullMode, lacShadowMapName, "Invert cull mode" );
                lDebugInterface.RegisterVariable( &maTsmBBInfo[luI].mfTsmSlideBack, lacShadowMapName, "TSM slideback" );
                lDebugInterface.SetStep( &maTsmBBInfo[luI].mfTsmSlideBack, 0.05f );
                lDebugInterface.RegisterVariable( &maTsmBBInfo[luI].mbDebugRender, lacShadowMapName, "DebugRender" );
            }
        }
    }

    // ========================================================================
    // GetRenderShadowMapView / GetCgsShadowMapCamera / GetFrustum are header-inline
    // (BrnShadowMap.h:108 / :147 / :165, DWARF); their ARTIST readers are
    // WorldModule::GenerateFrustumQueries @0x827DADF8 and GenerateShadowMapDispatchLists
    // @0x827C96D8 -- the offsets in the comments are the console loads/stores those
    // bodies perform on the embedded ShadowMap at WorldModule+6170336.
    // ========================================================================

    // GetCurrentShadowMap / SetCurrentShadowMap / SetRenderingShadowMap and the Get* toggles are
    // header-inline (BrnShadowMap.h:111..:182): ARTIST has no out-of-line copy. Their readers are
    // WorldModule::GenerateShadowMapDispatchLists @0x827C96D8 (the stores of each pass) and
    // RaceCarEntityModule's shadow cull read (ARTIST 822E7C98 and 822E821C read the active slot).

    // BrnShadowMap.cpp:816 (DWARF). ComputeTSMMatrix fills one record per map, DebugRender draws it.
    struct TsmDebugRenderInfo
    {
        Vector3               maFrustumPoints[8];         // :818, +0x000
        Vector3               maTrapezoidPointsWorld[4];  // :819, +0x080
        Vector3               mCentreLineStart;           // :820, +0x0C0
        Vector3               mCentreLineEnd;             // :821, +0x0D0
        Vector3               mQ;                         // :822, +0x0E0
        Vector3               mFocusLineCentrePoint;      // :823, +0x0F0
        CgsGeometric::Frustum mCameraFrustum;             // :824, +0x100
        Vector3               maTrapezoidPoints2[4];      // :825, +0x180
        Vector3               mSideLineStart[2];          // :827, +0x1C0
        Vector3               mSideLineEnd[2];            // :828, +0x1E0
        Vector3               mBaseLineStart[2];          // :829, +0x200
        Vector3               mBaseLineEnd[2];            // :830, +0x220
        Matrix44              mLightToWorld;              // :831, +0x240
    };
    CGS_STATIC_ASSERT((sizeof(TsmDebugRenderInfo) == 640), "ARTIST 0x827C21D0 steps the TSM debug records by 0x280");
    TsmDebugRenderInfo gTsmDebugRenderInfo[KU_NUM_SHADOW_MAPS];   // :832, 0x8300E220

    // BrnShadowMap.cpp:849, X360 0x827BFF58. The trapezoidal shadow map fit (Martin and Tan) of one map: the camera's sub-frustum in the
    // light's post-projective plane, the trapezoid around it, and the matrix that maps the trapezoid to the unit square.
    void ShadowMap::ComputeTSMMatrix(u32 luMapIndex, CgsGraphics::Camera& lCamera)
    {
        TsmBBInfo& lTsmBBInfo = maTsmBBInfo[luMapIndex];                       // :851
        CgsGeometric::Frustum lFrustum;                                        // :855

        if (mbUpdateTsmCamera)
        {
            lTsmBBInfo.mWorldToLight = maCgsShadowMapCamera[luMapIndex].GetViewProjectionMatrix();
            lCamera.Clone(&lTsmBBInfo.mCamera);
            lTsmBBInfo.mCamera.SetNearClipPlane(rw::math::vpu::Max(lTsmBBInfo.mfNearClip, lTsmBBInfo.mCamera.GetNearClipPlane()));
            lTsmBBInfo.mCamera.SetFarClipPlane(rw::math::vpu::Min(lTsmBBInfo.mfFarClip, lTsmBBInfo.mCamera.GetFarClipPlane()));
        }

        const Matrix44& lWorldToLight = lTsmBBInfo.mWorldToLight;              // :863
        Matrix44 lWorldToLight2d = lWorldToLight;                              // :864
        lWorldToLight2d.SetZColumn(rw::math::vpu::GetVector4_Zero());

        {
            rw::collision::Frustum lRwFrustum;                           // :867
            lTsmBBInfo.mCamera.GetFrustum(lRwFrustum);
            lFrustum.SetFromRwFrustum(lRwFrustum);
        }

        Vector3 lFrustumPoints[8];                                             // :876
        lFrustum.CalcVertices(reinterpret_cast<Vector4*>(lFrustumPoints));     // CalcVertices still takes Vector4*; DWARF CgsFrustum.h:128 has Vector3*

        Vector3 lFrustumPointsLightSpace[8];                                   // :880
        for (u32 luI = 0; luI < 8; ++luI)                                      // :881
        {
            lFrustumPointsLightSpace[luI] = rw::math::vpu::TransformPoint(lFrustumPoints[luI], lWorldToLight2d);
        }

        const Vector3 lCentreLineStart = (lFrustumPointsLightSpace[0] + lFrustumPointsLightSpace[1]
                                        + lFrustumPointsLightSpace[2] + lFrustumPointsLightSpace[3]) / 4.0f;   // :889
        const Vector3 lCentreLineEnd = (lFrustumPointsLightSpace[4] + lFrustumPointsLightSpace[5]
                                      + lFrustumPointsLightSpace[6] + lFrustumPointsLightSpace[7]) / 4.0f;     // :895
        const Vector3 lFocusLineCentrePoint = (lCentreLineStart + lCentreLineEnd) * 0.5f;   // :901
        Vector3 lCentreLineVec = rw::math::vpu::Normalize(lCentreLineEnd - lCentreLineStart);   // :902
        const Vector3 lBaseLineVec(lCentreLineVec.Y(), -lCentreLineVec.X(), rw::math::vpu::GetVecFloat_Zero());   // :909

        // The extreme points along the centre line carry the base and the top line.
        VecFloat lDistance = rw::math::vpu::Dot(lCentreLineVec, lFrustumPointsLightSpace[0]);   // :912
        VecFloat lNearestDistance = lDistance;                                 // :913
        VecFloat lFurthestDistance = lDistance;                                // :914
        Vector3 lNearestPoint = lFrustumPointsLightSpace[0];                   // :915
        Vector3 lFurthestPoint = lFrustumPointsLightSpace[0];                  // :916
        for (u32 luI = 1; luI < 8; ++luI)                                      // :917
        {
            lDistance = rw::math::vpu::Dot(lCentreLineVec, lFrustumPointsLightSpace[luI]);
            if (lDistance < lNearestDistance)
            {
                lNearestDistance = lDistance;
                lNearestPoint = lFrustumPointsLightSpace[luI];
            }
            if (lDistance > lFurthestDistance)
            {
                lFurthestDistance = lDistance;
                lFurthestPoint = lFrustumPointsLightSpace[luI];
            }
        }
        const Vector3 lBaseLineStart = lFurthestPoint;                         // :932
        const Vector3 lTopLineStart = lNearestPoint;                           // :933

        const VecFloat lCentreLineStartOffset = rw::math::vpu::Dot(lCentreLineStart, lCentreLineVec);   // :936
        const Vector3 lBaseLineCentre = lCentreLineStart + lCentreLineVec * (lFurthestDistance - lCentreLineStartOffset);   // :937
        const Vector3 lTopLineCentre = lCentreLineStart + lCentreLineVec * (lNearestDistance - lCentreLineStartOffset);     // :938

        // Slide the eye point back from the top line so that the focus region fills the requested share of the map.
        const VecFloat lFocusRegionDistance = rw::math::vpu::Dot(lFocusLineCentrePoint, lCentreLineVec) - lNearestDistance;   // :941
        const VecFloat lBaseToTopDist = lFurthestDistance - lNearestDistance;  // :951
        const VecFloat lN = (lBaseToTopDist * lFocusRegionDistance + lBaseToTopDist * lFocusRegionDistance * lTsmBBInfo.mfTsmSlideBack)
                          / (lBaseToTopDist - lFocusRegionDistance * 2.0f - lBaseToTopDist * lTsmBBInfo.mfTsmSlideBack);   // :952
        const Vector3 lQ = lTopLineCentre + lCentreLineVec * -lN;              // :956

        Vector3 lSideLineRightVec = lCentreLineVec;                            // :959
        Vector3 lSideLineRightStart = lTopLineCentre;                          // :960
        Vector3 lSideLineLeftVec = lCentreLineVec;                             // :961
        Vector3 lSideLineLeftStart = lTopLineCentre;                           // :962

        // A point is on the silhouette when every other point lies on one side of the line from lQ through it.
        for (u32 luI = 0; luI < 8; ++luI)                                      // :965
        {
            const Vector3 lLineVec = rw::math::vpu::Normalize(lFrustumPointsLightSpace[luI] - lQ);   // :968
            const Vector3 lLineVecNormal(lLineVec.GetY(), -lLineVec.GetX(), lLineVec.GetZ());   // :969
            const VecFloat lLineD = rw::math::vpu::Dot(lLineVecNormal, lFrustumPointsLightSpace[luI]);   // :970

            bool lbPositivePointsFound = false;                                // :973
            bool lbNegativePointsFound = false;                                // :974
            for (u32 luJ = 0; luJ < 8; ++luJ)                                  // :975
            {
                if (luI != luJ)
                {
                    const VecFloat lPointD = rw::math::vpu::Dot(lLineVecNormal, lFrustumPointsLightSpace[luJ]);   // :979
                    if (lPointD >= lLineD)
                    {
                        lbPositivePointsFound = true;
                    }
                    else
                    {
                        lbNegativePointsFound = true;
                    }
                }
            }

            if (lbPositivePointsFound && !lbNegativePointsFound)               // :990
            {
                lSideLineLeftVec = lLineVec;
                lSideLineLeftStart = lFrustumPointsLightSpace[luI];
            }
            else if (lbNegativePointsFound && !lbPositivePointsFound)          // :995
            {
                lSideLineRightVec = lLineVec;
                lSideLineRightStart = lFrustumPointsLightSpace[luI];
            }
        }

        static bool sbSwapLeftAndRight = false;                                // :1002, 0x8300FB34
        if (sbSwapLeftAndRight)
        {
            // DWARF lists no local for the held side.
            const Vector3 lTempStart = lSideLineRightStart;
            const Vector3 lTempVec = lSideLineRightVec;
            lSideLineRightStart = lSideLineLeftStart;
            lSideLineRightVec = lSideLineLeftVec;
            lSideLineLeftStart = lTempStart;
            lSideLineLeftVec = lTempVec;
        }

        Vector4 laTrapezoidPoints[4];                                          // :1017
        laTrapezoidPoints[0] = _LineIntersection2d(lBaseLineStart, lBaseLineVec, lSideLineLeftStart, lSideLineLeftVec);
        laTrapezoidPoints[1] = _LineIntersection2d(lBaseLineStart, lBaseLineVec, lSideLineRightStart, lSideLineRightVec);
        laTrapezoidPoints[2] = _LineIntersection2d(lTopLineStart, lBaseLineVec, lSideLineRightStart, lSideLineRightVec);
        laTrapezoidPoints[3] = _LineIntersection2d(lTopLineStart, lBaseLineVec, lSideLineLeftStart, lSideLineLeftVec);

        // The trapezoid to unit square map: T1 centre of the top edge to the origin, R top edge onto the x axis, T2 the eye point to
        // the origin, H shear the centre line onto the y axis, S1 scale, N the projective map, T3 and S2 centre and scale y.
        Vector4 lVecU = (laTrapezoidPoints[2] + laTrapezoidPoints[3]) * rw::math::vpu::GetVecFloat_Half();   // :1028
        Vector4 lVecV;                                                         // :1029

        Matrix44 lTransformT1(                                                 // :1032
            Vector4(rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(-lVecU.GetX(), -lVecU.GetY(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One()));
        lVecV = rw::math::vpu::Normalize(laTrapezoidPoints[2] - laTrapezoidPoints[3]);
        Matrix44 lTransformR(                                                  // :1040
            Vector4(lVecV.GetX(), lVecV.GetY(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(-lVecV.GetY(), lVecV.GetX(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One()));
        Matrix44 lTransformT1xR = lTransformT1 * lTransformR;                  // :1047

        Vector4 lQ4T = Vector4(lQ, rw::math::vpu::GetVecFloat_One()) * lTransformT1xR;   // :1048
        const Matrix44 lTransformT2(                                           // :1049
            Vector4(rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(-lQ4T.X(), -lQ4T.Y(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One()));
        Matrix44 lTransformT1xRxT2 = lTransformT1xR * lTransformT2;            // :1056

        lVecU = lVecU * lTransformT1xRxT2;
        const Matrix44 lTransformH(                                            // :1058
            Vector4(rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(-lVecU.X() / lVecU.Y(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One()));
        Matrix44 lTransformT1xRxT2xH = lTransformT1xRxT2 * lTransformH;        // :1065

        lVecU = laTrapezoidPoints[2] * lTransformT1xRxT2xH;
        const Matrix44 lTransformS1(                                           // :1067
            Vector4(rw::math::vpu::GetVecFloat_One() / lVecU.X(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One() / lVecU.Y(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One()));
        Matrix44 lTransformT1xRxT2xHxS1 = lTransformT1xRxT2xH * lTransformS1;  // :1073

        const Matrix44 lTransformN(                                            // :1076
            Vector4(rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()));
        Matrix44 lTransformT1xRxT2xHxS1xN = lTransformT1xRxT2xHxS1 * lTransformN;   // :1083

        lVecU = laTrapezoidPoints[2] * lTransformT1xRxT2xHxS1xN;
        lVecV = laTrapezoidPoints[0] * lTransformT1xRxT2xHxS1xN;
        const Matrix44 lTransformT3(                                           // :1086
            Vector4(rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), (lVecU.Y() / lVecU.W() + lVecV.Y() / lVecV.W()) * -rw::math::vpu::GetVecFloat_Half(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One()));
        Matrix44 lTransformT1xRxT2xHxS1xNxT3 = lTransformT1xRxT2xHxS1xN * lTransformT3;   // :1093

        lVecU = laTrapezoidPoints[0] * lTransformT1xRxT2xHxS1xNxT3;
        const Matrix44 lTransformS2(                                           // :1095
            Vector4(rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), -lVecU.W() / lVecU.Y(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One()));
        lTsmBBInfo.mBestFitMatrix = lTransformT1xRxT2xHxS1xNxT3 * lTransformS2;   // :1101

        if (!lTsmBBInfo.mbInvertCullMode)                                      // :1104
        {
            const Matrix44 lTransformInvertCullMode(                           // :1106
                Vector4(-rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
                Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
                Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero()),
                Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One()));
            lTsmBBInfo.mBestFitMatrix = lTsmBBInfo.mBestFitMatrix * lTransformInvertCullMode;
        }

        maCgsShadowMapCamera[luMapIndex].GetCgsFrustumParallel(maFrustum[luMapIndex]);   // :1117

        Matrix44 lIdentity = rw::math::vpu::GetMatrix44_Identity();            // :1121
        Matrix44 lTestMatrixRxT1 = lTransformR * lTransformT1;                 // :1122
        Matrix44* lpMatrices[11] =                                             // :1123
        {
            &lIdentity,
            &lTransformT1,
            &lTransformT1xR,
            &lTransformT1xRxT2,
            &lTransformT1xRxT2xH,
            &lTransformT1xRxT2xHxS1,
            &lTransformT1xRxT2xHxS1xN,
            &lTransformT1xRxT2xHxS1xNxT3,
            &lTsmBBInfo.mBestFitMatrix,
            &lTransformR,
            &lTestMatrixRxT1,
        };
        static s32 siMatrixIndex = 5;                                          // :1137, 0x82F30E24

        if (mbUpdateDebugRender)                                               // :1139
        {
            Vector3 lFirstFrustumPoint = rw::math::vpu::TransformPoint(lFrustumPoints[0], lWorldToLight);   // :1141
            const Matrix44 lLightToWorld = rw::math::vpu::Inverse(lWorldToLight);   // :1143
            const Vector3 lZOffset(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), lFirstFrustumPoint.Z());   // :1144
            TsmDebugRenderInfo& lDebugInfo = gTsmDebugRenderInfo[luMapIndex];  // :1145

            lDebugInfo.mCameraFrustum = lFrustum;                              // :1147
            lDebugInfo.mCentreLineStart = rw::math::vpu::TransformPoint(lBaseLineCentre + lZOffset, lLightToWorld);
            lDebugInfo.mCentreLineEnd   = rw::math::vpu::TransformPoint(lTopLineCentre + lZOffset, lLightToWorld);
            for (u32 luI = 0; luI < 4; ++luI)                                  // :1151
            {
                lDebugInfo.maTrapezoidPointsWorld[luI] = rw::math::vpu::TransformPoint(
                    Vector3((laTrapezoidPoints[luI] / laTrapezoidPoints[luI].GetW()).GetVector()) + lZOffset, lLightToWorld);
                lDebugInfo.maTrapezoidPoints2[luI] = rw::math::vpu::TransformPoint(
                    Vector3(((laTrapezoidPoints[luI] * *lpMatrices[siMatrixIndex])
                             / (laTrapezoidPoints[luI] * *lpMatrices[siMatrixIndex]).GetW()).GetVector()) + lZOffset, lLightToWorld);
            }

            lDebugInfo.mQ                    = rw::math::vpu::TransformPoint(lQ + lZOffset, lLightToWorld);   // :1157
            lDebugInfo.mFocusLineCentrePoint = rw::math::vpu::TransformPoint(lFocusLineCentrePoint + lZOffset, lLightToWorld);
            lDebugInfo.mSideLineStart[0]     = rw::math::vpu::TransformPoint(lSideLineLeftStart + lZOffset, lLightToWorld);   // :1160
            lDebugInfo.mSideLineEnd[0]       = rw::math::vpu::TransformPoint(lSideLineLeftStart + lSideLineLeftVec + lZOffset, lLightToWorld);
            lDebugInfo.mSideLineStart[1]     = rw::math::vpu::TransformPoint(lSideLineRightStart + lZOffset, lLightToWorld);
            lDebugInfo.mSideLineEnd[1]       = rw::math::vpu::TransformPoint(lSideLineRightStart + lSideLineRightVec + lZOffset, lLightToWorld);
            lDebugInfo.mBaseLineStart[0]     = rw::math::vpu::TransformPoint(lBaseLineStart + lZOffset, lLightToWorld);
            lDebugInfo.mBaseLineEnd[0]       = rw::math::vpu::TransformPoint(lBaseLineStart + lBaseLineVec + lZOffset, lLightToWorld);
            lDebugInfo.mBaseLineStart[1]     = rw::math::vpu::TransformPoint(lTopLineStart + lZOffset, lLightToWorld);
            lDebugInfo.mBaseLineEnd[1]       = rw::math::vpu::TransformPoint(lTopLineStart + lBaseLineVec + lZOffset, lLightToWorld);

            for (u32 luI = 0; luI < 8; ++luI)                                  // :1169
            {
                lDebugInfo.maFrustumPoints[luI] = lFrustumPoints[luI];
            }
            lDebugInfo.mLightToWorld = lLightToWorld;                          // :1173
        }
    }


    // ------------------------------------------------------------------------
    // File-scope BSS the shadow constant stage shares with the bounding-box
    // solve (the X360 addresses are this TU's .bss block):
    //   unk_8300F470  -- the post-view-projection matrix the c14 upload
    //                    multiplies every cascade VP with (clip -> shadow UV).
    //   unk_8300F9A0  -- the per-map second-stage matrix triple (64B stride).
    //   unk_8300E9F0  -- the matrix substituted for DISABLED maps.
    //   unk_8300FB00  -- the row-3 (translation) add applied to every result.
    // WRITERS RECOVERED 2026-08-12 (this corrects the previous "writer not
    // recovered" claim, which was FALSE and left all four blobs at zero -- with
    // K_SCALE_AND_BIAS_MATRIX zeroed every shadow lookup samples UV (0,0),
    // i.e. no shadows at all). They are not written by any *named* function: they
    // are C++ file-scope objects with dynamic initialisers, emitted as a run of
    // unnamed `blr`-terminated init thunks in .text at 0x82C6AF00..0x82C6B460 and
    // called from the CRT init-array. Each thunk was disassembled instruction by
    // instruction and its stack scratch replayed store-by-store (every one of the
    // 48 KA_SINGLE_SHADOWMAP_BIAS_AND_SCALE slots is written exactly once, and each
    // `lvx128 v0, r0, r10` reads only slots already stored):
    //
    //   0x82C6AF60 -> unk_8300FB00  gShadowConstantRowOffset
    //   0x82C6AFF0 -> unk_8300F470  K_SCALE_AND_BIAS_MATRIX
    //   0x82C6B098 -> unk_8300E9F0  K_DISABLE_MATRIX
    //   0x82C6B130 -> unk_8300F9A0  KA_SINGLE_SHADOWMAP_BIAS_AND_SCALE[3]
    //
    // Contributing rodata (all byte-dumped big-endian): flt_82001C98 == 1.0,
    // flt_82001CC0 == 0.0, flt_82001DA0 == 0.5, flt_82004C78 == -0.5,
    // flt_820065E0 == 1/3, flt_8200AECC == 2/3, flt_820CD728 == 0.000390625,
    // flt_820CD724 == 0.00025510203.
    // ------------------------------------------------------------------------

    // DWARF order (ARTIST's _cinit slots 0x82CD29E4..0x82CD2A00): the row offset, the two :78/:79 terms, then the three
    // matrices (:129 K_SCALE_AND_BIAS_MATRIX 29F0, :135 K_DISABLE_MATRIX 29F4, :225 KA_SINGLE_SHADOWMAP_BIAS_AND_SCALE 29F8; the
    // PS3 DecFIGS SetConstants 0xA5EAF4 loads the same three by name), then :783 / :784. DWARF has no name for the row offset.

    // The half-texel row-3 add applied to every result. Init thunk @0x82C6AF60
    // (lanes 2/3 written from flt_82001CC0 == 0.0).
    static Vector4 gShadowConstantRowOffset = MakeShadowVector4(
        0.000390625f,      // flt_820CD728 (0x39CCCCCD)
        0.00025510203f,    // flt_820CD724 (0x3985BF37)
        0.0f, 0.0f);       // unk_8300FB00

    // BrnShadowMap.cpp:78/79 (DWARF) -- unk_8300F980 / unk_8300F5C0, the two
    // terms of the ideal-aspect-ratio area penalty `t = clamp01((err - 1 - A) * B)`.
    // Both were previously only DERIVED; now CONFIRMED 2026-08-12 from their init
    // thunks: @0x82C6AFA0 splats flt_82003F40 == 0.25 into unk_8300F980, and
    // @0x82C6AFC8 splats flt_82058310 == 0x3FAAAAAB == 1.3333334 (== 1/0.75) into
    // unk_8300F5C0. The derivation was exactly right.
    const VecFloat K_VECFLOAT_ZEROPOINTTWOFIVE            = VecFloat(0.25f);   // unk_8300F980 (dumped)
    const VecFloat K_VECFLOAT_ONE_OVER_ZEROPOINTSEVENFIVE = VecFloat(1.3333334f);       // unk_8300F5C0 (dumped)

    // Clip -> shadow-UV bias: x' = 0.5x + 0.5, y' = -0.5y + 0.5 (the Y flip is the
    // D3D clip-to-texture convention). Init thunk @0x82C6AFF0.
    static Matrix44 K_SCALE_AND_BIAS_MATRIX = MakeShadowMatrix( // unk_8300F470
        MakeShadowVector4( 0.5f,  0.0f, 0.0f, 0.0f ),
        MakeShadowVector4( 0.0f, -0.5f, 0.0f, 0.0f ),
        MakeShadowVector4( 0.0f,  0.0f, 1.0f, 0.0f ),
        MakeShadowVector4( 0.5f,  0.5f, 0.0f, 1.0f ) );

    // Substituted for a DISABLED map: identity apart from wAxis.y == 1, which
    // pushes the sampled V to 1.0 (off the top of every cascade strip) so the
    // lookup can never report "in shadow". Init thunk @0x82C6B098.
    static Matrix44 K_DISABLE_MATRIX = MakeShadowMatrix( // unk_8300E9F0
        MakeShadowVector4( 1.0f, 0.0f, 0.0f, 0.0f ),
        MakeShadowVector4( 0.0f, 1.0f, 0.0f, 0.0f ),
        MakeShadowVector4( 0.0f, 0.0f, 1.0f, 0.0f ),
        MakeShadowVector4( 0.0f, 1.0f, 0.0f, 1.0f ) );

    // The per-cascade atlas map: identity in X/Z, Y scaled to 1/3 of the target
    // and translated to the cascade's own third (0, 1/3, 2/3) -- a 1x3 vertical
    // strip atlas. Init thunk @0x82C6B130 (stores base+0x00..0xB0 in the order
    // 0x30,0x20,0x10,0x00,0x70,0x60,0x50,0x40,0xB0,0xA0,0x90,0x80).
    // 0.333333343f / 0.666666687f are the exact dumped bit patterns of
    // flt_820065E0 (0x3EAAAAAB) and flt_8200AECC (0x3F2AAAAB).
    static Matrix44 KA_SINGLE_SHADOWMAP_BIAS_AND_SCALE[KU_NUM_SHADOW_MAPS] =   // unk_8300F9A0
    {
        MakeShadowMatrix( MakeShadowVector4( 1.0f, 0.0f, 0.0f, 0.0f ),
                          MakeShadowVector4( 0.0f, 0.333333343f, 0.0f, 0.0f ),
                          MakeShadowVector4( 0.0f, 0.0f, 1.0f, 0.0f ),
                          MakeShadowVector4( 0.0f, 0.0f, 0.0f, 1.0f ) ),
        MakeShadowMatrix( MakeShadowVector4( 1.0f, 0.0f, 0.0f, 0.0f ),
                          MakeShadowVector4( 0.0f, 0.333333343f, 0.0f, 0.0f ),
                          MakeShadowVector4( 0.0f, 0.0f, 1.0f, 0.0f ),
                          MakeShadowVector4( 0.0f, 0.333333343f, 0.0f, 1.0f ) ),
        MakeShadowMatrix( MakeShadowVector4( 1.0f, 0.0f, 0.0f, 0.0f ),
                          MakeShadowVector4( 0.0f, 0.333333343f, 0.0f, 0.0f ),
                          MakeShadowVector4( 0.0f, 0.0f, 1.0f, 0.0f ),
                          MakeShadowVector4( 0.0f, 0.666666687f, 0.0f, 1.0f ) ),
    };

    // BrnShadowMap.cpp:783 / :784 (DWARF) -- `const VecFloat K_SHADOWMAP_MIN_ROTATION_DEGREES` / `K_SHADOWMAP_MIN_TRANSLATION_METRES`:
    // slots 0x82CD29FC (init 0x82C6B2D8, splat of flt 2.0 -> unk_8300F5A0) and 0x82CD2A00 (init 0x82C6B300, splat of 0.2 -> unk_8300F3D0),
    // between KA_SINGLE_SHADOWMAP_BIAS_AND_SCALE (:225) and K_1_OVER_4 (:1219).
    const VecFloat K_SHADOWMAP_MIN_ROTATION_DEGREES = VecFloat(2.0f);
    const VecFloat K_SHADOWMAP_MIN_TRANSLATION_METRES = VecFloat(0.2f);


    // BrnWorld::ShadowMap::CalculateShadowMapCameras, X360 0x827DA820: builds each map's light camera from the render camera, fits it
    // by the map's type, then pulls the far plane in to the furthest visible corner when mbDynamicFarClipPlane is set.
    void ShadowMap::CalculateShadowMapCameras(Vector3 lLightDirection,
                                              const BrnDirector::Camera::Camera* lpBrnCamera)
    {
        const Vector3 lLightOffset = lLightDirection * mfEyeOffset;            // :642
        u32 luShadowMapIndex;                                                  // :643
        for (luShadowMapIndex = 0; luShadowMapIndex < KU_NUM_SHADOW_MAPS; ++luShadowMapIndex)
        {
            u32 luScaleOffsetIndex = luShadowMapIndex;                         // :647
            maShadowMapCamera[luShadowMapIndex] = *lpBrnCamera;
            maShadowMapCamera[luShadowMapIndex].SetFOV(70.0f);
            if (maShadowMapTypes[luShadowMapIndex] != E_SHADOWMAP_TYPE_ORTHO)
            {
                luScaleOffsetIndex = 0;
            }

            {
                Matrix44Affine lLsm;                                           // :656
                // ARTIST 0x827DA93C keeps the un-offset focus point in the member.
                mShadowMapFocusPoint = lpBrnCamera->GetTransform().GetW()
                                     + lpBrnCamera->GetTransform().GetZ() * mafShadowMapAtOffset[luScaleOffsetIndex];
                {
                    const Vector3 lEyePos = mShadowMapFocusPoint + Vector3(0.0f, KF_SHADOW_CAM_WORLD_Y_OFFSET, 0.0f);   // :661
                    const Vector3 lLookAtPos = lEyePos + lLightOffset;         // :662
                    const Vector3 lUpVector = lpBrnCamera->GetTransform().GetZ();   // :663
                    lLsm = BrnDirector::Camera::Utils::CreateLookAt(lEyePos, lLookAtPos, lUpVector);
                }
                maShadowMapCamera[luShadowMapIndex].SetTransform(lLsm);
                maShadowMapCamera[luShadowMapIndex].ValidateTransformWithDebugInfo();
            }

            maShadowMapCamera[luShadowMapIndex].CopyToCgsCamera(&maCgsShadowMapCamera[luShadowMapIndex]);
            maCgsShadowMapCamera[luShadowMapIndex].SetAspectRatio(1.0f);
            maCgsShadowMapCamera[luShadowMapIndex].SetFarClipPlane(mfShadowMapFarPlane);
            maCgsShadowMapCamera[luShadowMapIndex].SetNearClipPlane(mfShadowMapNearPlane);
            maCgsShadowMapCamera[luShadowMapIndex].UpdateOrthogonalProjectionMatrix(mafShadowMapOrthoScale[luScaleOffsetIndex]);
        }

        CgsGraphics::Camera lViewCamera;                                       // :682
        lpBrnCamera->CopyToCgsCamera(&lViewCamera);

        for (luShadowMapIndex = 0; luShadowMapIndex < KU_NUM_SHADOW_MAPS; ++luShadowMapIndex)   // :686
        {
            switch (maShadowMapTypes[luShadowMapIndex])                        // :689
            {
            case E_SHADOWMAP_TYPE_ORTHO:
                maCgsShadowMapCamera[luShadowMapIndex].GetCgsFrustumParallel(maFrustum[luShadowMapIndex]);
                break;

            case E_SHADOWMAP_TYPE_TSM:
            {
                ComputeTSMMatrix(luShadowMapIndex, lViewCamera);
                const Matrix44& lProj = maCgsShadowMapCamera[luShadowMapIndex].GetProjectionMatrix();   // :700
                maCgsShadowMapCamera[luShadowMapIndex].SetProjectionMatrix(lProj * maTsmBBInfo[luShadowMapIndex].mBestFitMatrix);
                break;
            }

            case E_SHADOWMAP_TYPE_BOUNDINGBOX:
            {
                ComputeBoundingBoxMatrix(luShadowMapIndex, lViewCamera);
                const Matrix44& lProj = maCgsShadowMapCamera[luShadowMapIndex].GetProjectionMatrix();   // :707
                maCgsShadowMapCamera[luShadowMapIndex].SetProjectionMatrix(lProj * maTsmBBInfo[luShadowMapIndex].mBestFitMatrix);
                break;
            }

            case E_SHADOWMAP_TYPE_CACHED:
                break;
            }
        }

        if (mbDynamicFarClipPlane && maShadowMapTypes[0] == E_SHADOWMAP_TYPE_BOUNDINGBOX)   // :720
        {
            const Matrix44 lWorldToShadowClip = maCgsShadowMapCamera[0].GetViewProjectionMatrix();   // :722

            CgsGraphics::Camera lSubsetFrustumCamera;                          // :726
            CgsGeometric::Frustum lSubsetFrustum;                              // :727
            lViewCamera.Clone(&lSubsetFrustumCamera);
            lSubsetFrustumCamera.SetNearClipPlane(rw::math::vpu::Max(maTsmBBInfo[0].mfNearClip, lSubsetFrustumCamera.GetNearClipPlane()));
            lSubsetFrustumCamera.SetFarClipPlane(rw::math::vpu::Min(maTsmBBInfo[2].mfFarClip, lSubsetFrustumCamera.GetFarClipPlane()));
            lSubsetFrustumCamera.GetCgsFrustum(lSubsetFrustum);

            Vector3 lFrustumVertices[8];                                       // :733
            lSubsetFrustum.CalcVertices(reinterpret_cast<Vector4*>(lFrustumVertices));

            VecFloat lMaxZ = rw::math::vpu::GetVecFloat_Zero();                // :737
            for (u32 luI = 0; luI < 8; ++luI)                                  // :738
            {
                const Vector4 lVert(lFrustumVertices[luI], rw::math::vpu::GetVecFloat_One());   // :740
                const Vector4 lVertShadowMap = lVert * lWorldToShadowClip;     // :741
                lMaxZ = rw::math::vpu::Max<VecFloat>(lMaxZ, lVertShadowMap.GetZ());
            }

            const f32 lfNewFrustumLength = mfShadowMapFarPlane - mfShadowMapNearPlane;   // :746
            mfShadowMapFarPlane = mfShadowMapNearPlane + lfNewFrustumLength * lMaxZ.GetFloat() + mfDynamicFarClipOffset;

            const VecFloat lFrustumLength = VecFloat(mfShadowMapFarPlane - mfShadowMapNearPlane);   // :751
            const VecFloat lZZ = rw::math::vpu::GetVecFloat_One() / lFrustumLength;                 // :752
            const VecFloat lWZ = lZZ * VecFloat(-mfShadowMapNearPlane);                            // :753
            for (u32 luI = 0; luI < KU_NUM_SHADOW_MAPS; ++luI)                 // :754
            {
                Matrix44 lProjectionMatrix = maCgsShadowMapCamera[luI].GetProjectionMatrix();   // :756
                Vector4 lZRow = lProjectionMatrix.zAxis;                       // :757
                Vector4 lWRow = lProjectionMatrix.wAxis;                       // :758
                lZRow.SetZ(lZZ);
                lWRow.SetZ(lWZ);
                lProjectionMatrix.GetRow(2) = lZRow;
                lProjectionMatrix.GetRow(3) = lWRow;
                maCgsShadowMapCamera[luI].SetProjectionMatrix(lProjectionMatrix);
            }
        }

        SetConstants(lpBrnCamera);                                             // :768

        for (u32 luI = 0; luI < KU_NUM_SHADOW_MAPS; ++luI)                     // :772
        {
            if (maTsmBBInfo[luI].mbDebugRender)
            {
                DebugRender(luI);
            }
        }
    }

    // BrnWorld::ShadowMap::SetConstants, X360 0x827C16E0: stages c14 (one matrix per map), c15, c16 and, through ObjectCSMSelect, c17.
    void ShadowMap::SetConstants(const BrnDirector::Camera::Camera* lpBrnCamera)
    {
        Vector3 lOffsetWorld;                                                  // :1847
        const Vector3 lMap0Offset = lpBrnCamera->GetTransform().GetZ() * mafShadowMapAtOffset[0];   // :1848
        const Vector3 lMap1Offset = lpBrnCamera->GetTransform().GetZ() * mafShadowMapAtOffset[1];   // :1849
        lOffsetWorld = lMap0Offset - lMap1Offset;
        mCachedOffsetWorld = lOffsetWorld;

        Matrix44 laWorldToLight[KU_NUM_SHADOW_MAPS];                           // :1853
        for (u32 luI = 0; luI < KU_NUM_SHADOW_MAPS; ++luI)                     // :1854
        {
            laWorldToLight[luI] = maCgsShadowMapCamera[luI].GetViewProjectionMatrix() * K_SCALE_AND_BIAS_MATRIX;
            laWorldToLight[luI] = laWorldToLight[luI] * KA_SINGLE_SHADOWMAP_BIAS_AND_SCALE[luI];
            if (!mabMapEnabled[luI])                                           // :1858
            {
                laWorldToLight[luI] = K_DISABLE_MATRIX;
            }
            // ARTIST 0x827C1970..0x827C198C; the PS3 build transposes the matrix here instead.
            laWorldToLight[luI].wAxis += gShadowConstantRowOffset;
        }
        CgsGraphics::mShaderConstantTable.SetShaderConstantArrayData(14u, laWorldToLight);

        ObjectCSMSelect(0.0f);                                                 // :1876

        f32 lfFadeVar = 1.0f;                                                         // :1886
        if (rw::math::fpu::Abs(maTsmBBInfo[2].mfFarClip - mfFadeStartDistance) > 0.001f)
        {
            lfFadeVar = maTsmBBInfo[2].mfFarClip / (maTsmBBInfo[2].mfFarClip - mfFadeStartDistance);
        }
        Vector4 lConstants(maTsmBBInfo[0].mfFarClip, maTsmBBInfo[1].mfFarClip, maTsmBBInfo[2].mfFarClip, lfFadeVar);   // :1891
        CgsGraphics::mShaderConstantTable.SetShaderConstantData(15u, lConstants);

        lConstants.SetX((maTsmBBInfo[0].mfFarClip + maTsmBBInfo[1].mfFarClip) * 0.5f);   // :1896
        lConstants.SetY(mfShadowFadeToValue);

        f32 lfBiasScale;                                                       // :1899
        {
            const f32 lfFrustumLength = mfShadowMapFarPlane - mfShadowMapNearPlane;   // :1902
            lfBiasScale = mfBiasFrustumLength / lfFrustumLength;
        }
        lConstants.SetZ(lfBiasScale);
        lConstants.SetW((1.0f / maTsmBBInfo[2].mfFarClip) * lfFadeVar);        // :1906
        CgsGraphics::mShaderConstantTable.SetShaderConstantData(16u, lConstants);
    }

    // ========================================================================
    // BrnWorld::ShadowMap::ObjectCSMSelect @0x827C1630
    //
    // Select the near/far CSM pair for an object at lfDistance: the split is
    // the midpoint of maTsmBBInfo[1]'s near/far clip pair (fadds + fmuls 0.5);
    // sel = (lfDistance >= mid) ? 1 : 0 (the fcmpu/blt), and c17 =
    // { (f32)sel, (f32)(sel + 1), maTsmBBInfo[sel].mfFarClip, 0 } (the two
    // std/fcfid integer->float conversions + the 0x320-stride far-clip load).
    // ========================================================================
    void ShadowMap::ObjectCSMSelect(f32 lfDistance) const
    {
        // DWARF locals luCSMIndex (:1815) and lfThresh (:1816). The index is set on both arms
        // (ARTIST li r11,0 before the compare, then blt over li r11,1; an initialised local
        // hoists the li above the threshold loads instead).
        u32 luCSMIndex;
        const f32 lfThresh = (maTsmBBInfo[1].mfFarClip + maTsmBBInfo[1].mfNearClip) * 0.5f;   // flt_82001DA0
        if (lfDistance < lfThresh)
        {
            luCSMIndex = 0;
        }
        else
        {
            luCSMIndex = 1;
        }

        CgsGraphics::mShaderConstantTable.SetShaderConstantData(
            17u, MakeShadowVector4( static_cast<f32>(luCSMIndex), static_cast<f32>(luCSMIndex + 1u),
                          maTsmBBInfo[luCSMIndex].mfFarClip, 0.0f ));
    }


    // ------------------------------------------------------------------------
    // BrnShadowMap.cpp:330 (DWARF). One candidate plane of the optimal shadow
    // view volume plus the score std::sort orders the candidate set by. 32
    // bytes (the X360 record stride, and the `srawi 5` element size every
    // std::_Sort/_Median/_Unguarded_partition instantiation divides by).
    // ------------------------------------------------------------------------
    struct CandidateViewVolumePlane
    {
        Vector3Plus mPlane;   // BrnShadowMap.cpp:339 -- {normal, D}, dot3(N,p) == D inside
        VecFloat    mScore;   // BrnShadowMap.cpp:340 -- sort key (broadcast lane)

        // BrnShadowMap.cpp:334
        bool operator<(const CandidateViewVolumePlane& lPlane) const
        {
            return mScore < lPlane.mScore;
        }
    };

    // BrnShadowMap.cpp:1187 (DWARF). The per-slot bounding-box debug blob
    // (unk_8300EA70, 768-byte stride) ComputeBoundingBoxMatrix fills and
    // DebugRender consumes.
    struct BoundingBoxDebugRenderInfo
    {
        Vector3               maFrustumPoints[8];    // :1189, +0x000
        CgsGeometric::Frustum mCameraFrustum;        // :1190, +0x080
        Vector3               maBoxPointsWorld[4];   // :1191, +0x100
        Vector3               maBoxPointsSquare[4];  // :1192, +0x140
        Vector3               mCentreLineStart;      // :1193, +0x180
        Vector3               mCentreLineEnd;        // :1194, +0x190
        Matrix44              mLightToWorld;         // :1195, +0x1A0
        Vector3               mSideLineStart[2];     // :1196, +0x1E0
        Vector3               mSideLineEnd[2];       // :1197, +0x200
        Vector3               mBaseLineStart[2];     // :1198, +0x220
        Vector3               mBaseLineEnd[2];       // :1199, +0x240
        VecFloat              mZOffset;              // :1200, +0x260
        f32                   mfAspectRatio;         // :1201, +0x270
        CgsGeometric::Frustum mLightFrustum;         // :1202, +0x280
    };
    CGS_STATIC_ASSERT((sizeof(BoundingBoxDebugRenderInfo) == 768),
                  "BoundingBoxDebugRenderInfo must be 768 bytes (X360 stride)");

    // BrnShadowMap.cpp:1203 (DWARF) -- unk_8300EA70.
    BoundingBoxDebugRenderInfo gBoundingBoxDebugRenderInfo[KU_NUM_SHADOW_MAPS];

    // BrnShadowMap.cpp:1219 (DWARF) -- unk_8300F630. The value was previously
    // only DERIVED; now CONFIRMED 2026-08-12 from the init thunk @0x82C6B328,
    // which splats flt_82003F40 == 0x3E800000 == 0.25 into unk_8300F630.
    VecFloat K_1_OVER_4 = VecFloat(0.25f);   // unk_8300F630 (dumped)

    // BrnShadowMap.cpp:1220 (DWARF) `extern VecFloat K_HALF` -- slot 0x82CD2A08, init 0x82C6B350: a splat of flt 0.5 -> unk_8300F610.
    VecFloat K_HALF = VecFloat(0.5f);

    // BrnShadowMap.cpp:1589-1592 (DWARF) -- unk_8300F990 / unk_8300E9A0 /
    // unk_8300E9D0 / unk_8300F460.
    //
    // ALL FOUR RECOVERED 2026-08-12 from their dynamic-initialiser thunks in the
    // 0x82C6AF00..0x82C6B460 run (each is `lfs f0, <rodata> ; stfs ; lvlx ;
    // vspltw v0,v0,0 ; stvx128` -- a splat of one rodata float into the 16-byte
    // slot), with the rodata floats byte-dumped:
    //   0x82C6B378 : unk_8300F990 <- flt_82002138 == 0x3C23D70A ==  0.01
    //   0x82C6B3A0 : unk_8300E9A0 <- flt_8201FDB8 == 0xBC23D70A == -0.01
    //   0x82C6B3C8 : unk_8300E9D0 <- flt_82004A20 == 0x41200000 == 10.0
    //   0x82C6B3F0 : unk_8300F460 <- flt_82001C98 == 0x3F800000 ==  1.0
    //
    // NAME<->ADDRESS BINDING (was an unpinned DWARF-ordering inference; SETTLED
    // here from the asm + the sort semantics). ComputeOptimalViewVolume picks the
    // edge-plane score at 0x827D8C84 / 0x827D8C6C:
    //     r4 = &unk_8300E9D0 (10.0)   used when the edge index <  4
    //     r5 = &unk_8300F460 ( 1.0)   used when the edge index >= 4
    // CandidateViewVolumePlane::operator< is a plain ascending score compare and
    // std::sort keeps only the first Min(count, 8), so a LOWER score means the
    // plane is kept -- i.e. lower score == higher priority. The near-clip plane
    // scores 0 (always first) and the opposing frustum planes score 2 - NdotL
    // (> 2). So 1.0 is the HIGH-priority score and 10.0 the LOW-priority one,
    // which sorts the four near-face edge planes dead last -- exactly right, the
    // camera's near face is the least useful supporting plane. The existing
    // `(luI < 4) ? K_LOW_PRIORITY : K_HIGH_PRIORITY` binding is therefore CORRECT
    // and is left as it stands.
    const VecFloat K_VERY_SMALL       = VecFloat(0.01f); // unk_8300F990 (dumped)
    const VecFloat K_MINUS_VERY_SMALL = VecFloat(-0.01f); // unk_8300E9A0 (dumped)
    const VecFloat K_LOW_PRIORITY     = VecFloat(10.0f);     // unk_8300E9D0 (dumped)
    const VecFloat K_HIGH_PRIORITY    = VecFloat(1.0f);     // unk_8300F460 (dumped)

    // BrnShadowMap.cpp:256 (DWARF `const CgsGeometric::Frustum::Vertices[24]`).
    // The twelve (start, end) vertex-index pairs of the sub-frustum's edge list.
    // RECOVERED from the fully unrolled gather the X360 emits at
    // 0x827D89E8..0x827D8B78 (each pair is a pinned lvx offset into the two
    // point arrays), NOT guessed: the near face walks 0-1-3-2, the far face
    // 4-5-7-6, then the four connecting edges. NOTE the last pair is {2, 7} and
    // not the {2, 6} a clean box would use -- that is what the shipping table
    // holds (the unrolled load re-uses the vertex-7 register for both edge 10
    // and edge 11), reproduced verbatim.
    // (Typed u32 here: the DWARF element type is a CgsGeometric::Frustum::Vertices
    // enum whose home header is outside this TU's ownership.)
    const u32 KA_FRUSTUM_VERT_LINE_INDICES[24] =
    {
        0, 1,   1, 3,   3, 2,   2, 0,      // near face loop
        4, 5,   5, 7,   7, 6,   6, 4,      // far face loop
        0, 4,   1, 5,   3, 7,   2, 7,      // the connecting edges (last pair per the shipping table)
    };

    // ========================================================================
    // BrnWorld::ShadowMap::ComputeBoundingBoxMatrix @0x827D91B0
    //
    // Fit the tightest oriented 2D box (in the cascade's post-projective light
    // plane) around the map's clamped sub-frustum, and turn that box into the
    // mBestFitMatrix post-projection CalculateShadowMapCameras multiplies the
    // cascade projection by. Pipeline:
    //
    //   1. gated on mbUpdateTsmCamera: snapshot the cascade camera's
    //      mViewProjection -> mWorldToLight and its mView -> mWorldToLightView,
    //      clone lCamera into the slot's TSM camera and clamp its near/far into
    //      [mfNearClip, mfFarClip] (the two fsel max/min + projection rebuilds).
    //   2. GetFrustumPerspective -> mSubFrustum.SetFromRwFrustum -> CalcVertices
    //      -> the 8 world-space sub-frustum corners.
    //   3. Each corner through mWorldToLight; keep the full projective point in
    //      lFrustumPointsLightSpace3d and the flattened (x, y, 0) point in
    //      lFrustumPointsLightSpace -- the whole solve runs in that 2D plane.
    //   4. Near/far face centres (quarter sums), their normalised difference,
    //      and its 2D perpendicular = the seed "base line" direction.
    //   5. KU_NUM_BOUNDING_BOX_ITERATIONS rotations of that direction about Z:
    //      per rotation take the min/max support points along the side vector
    //      (they carry the base and top lines) and along the negated base vector
    //      (they carry the two side lines), and keep the rotation whose
    //      width x height area is smallest (optionally weighted towards
    //      mfIdealAspectRatio).
    //   6. Intersect the four lines -> laBestBoxPoints (top-left, top-right,
    //      base-right, base-left); optionally cycle them by one so the long edge
    //      is the base (mbPreferShortAndFatProjection).
    //   7. Compose lTransformT1 (centre -> origin) * lTransformR (base edge ->
    //      +X) * lTransformS2 (corner 0 -> (1,1)) into mBestFitMatrix, then
    //      mirror X when mbInvertCullMode.
    //   8. Invert mWorldToLightView into mLightToWorldView and hand the whole
    //      thing to ComputeOptimalViewVolume, which writes the cascade's culling
    //      frustum.
    //   9. gated on mbUpdateDebugRender: fill gBoundingBoxDebugRenderInfo.
    // ========================================================================
    void ShadowMap::ComputeBoundingBoxMatrix(u32 luMapIndex, CgsGraphics::Camera& lCamera)
    {
        TsmBBInfo& lTsmBBInfo = maTsmBBInfo[luMapIndex];                       // :1230
        CgsGeometric::Frustum& lFrustum = lTsmBBInfo.mSubFrustum;              // :1234

        if (mbUpdateTsmCamera)
        {
            lTsmBBInfo.mWorldToLight = maCgsShadowMapCamera[luMapIndex].GetViewProjectionMatrix();
            lTsmBBInfo.mWorldToLightView = maCgsShadowMapCamera[luMapIndex].GetViewMatrix();
            lCamera.Clone(&lTsmBBInfo.mCamera);
            lTsmBBInfo.mCamera.SetNearClipPlane(rw::math::vpu::Max(lTsmBBInfo.mfNearClip, lTsmBBInfo.mCamera.GetNearClipPlane()));
            lTsmBBInfo.mCamera.SetFarClipPlane(rw::math::vpu::Min(lTsmBBInfo.mfFarClip, lTsmBBInfo.mCamera.GetFarClipPlane()));
        }

        const Matrix44& lWorldToLight = lTsmBBInfo.mWorldToLight;              // :1246
        {
            rw::collision::Frustum lRwFrustum;                           // :1248
            lTsmBBInfo.mCamera.GetFrustumPerspective(lRwFrustum, false);
            lFrustum.SetFromRwFrustum(lRwFrustum);
        }

        Vector3 lFrustumPoints[8];                                             // :1259
        lFrustum.CalcVertices(reinterpret_cast<Vector4*>(lFrustumPoints));     // CalcVertices still takes Vector4*; DWARF CgsFrustum.h:128 has Vector3*

        Vector3 lFrustumPointsLightSpace3d[8];                                 // :1263
        Vector3 lFrustumPointsLightSpace[8];                                   // :1264
        for (u32 luI = 0; luI < 8; ++luI)                                      // :1265
        {
            lFrustumPointsLightSpace3d[luI] = rw::math::vpu::TransformPoint(lFrustumPoints[luI], lWorldToLight);
            lFrustumPointsLightSpace[luI] = Vector3(lFrustumPointsLightSpace3d[luI].GetX(),
                                                    lFrustumPointsLightSpace3d[luI].GetY(),
                                                    rw::math::vpu::GetVecFloat_Zero());
        }

        const Vector3 lCentreLineStart = (lFrustumPointsLightSpace[0] + lFrustumPointsLightSpace[1]
                                        + lFrustumPointsLightSpace[2] + lFrustumPointsLightSpace[3]) * K_1_OVER_4;   // :1278
        const Vector3 lCentreLineEnd = (lFrustumPointsLightSpace[4] + lFrustumPointsLightSpace[5]
                                      + lFrustumPointsLightSpace[6] + lFrustumPointsLightSpace[7]) * K_1_OVER_4;     // :1284
        const Vector3 lFocusLineCentrePoint = (lCentreLineStart + lCentreLineEnd) * K_HALF;    // :1290
        Vector3 lCentreLineVec = rw::math::vpu::Normalize(lCentreLineEnd - lCentreLineStart);  // :1291

        Vector4 laBestBoxPoints[4] =                                           // :1296
        {
            rw::math::vpu::GetVector4_Zero(), rw::math::vpu::GetVector4_Zero(),
            rw::math::vpu::GetVector4_Zero(), rw::math::vpu::GetVector4_Zero(),
        };
        Vector3 lBestBoxBaseLineStart = rw::math::vpu::GetVector3_Zero();      // :1297
        Vector3 lBestBoxTopLineStart = rw::math::vpu::GetVector3_Zero();       // :1298
        Vector3 lBestBoxSideLineRightVec = rw::math::vpu::GetVector3_Zero();   // :1299
        Vector3 lBestBoxSideLineRightStart = rw::math::vpu::GetVector3_Zero(); // :1300
        Vector3 lBestBoxSideLineLeftVec = rw::math::vpu::GetVector3_Zero();    // :1301
        Vector3 lBestBoxSideLineLeftStart = rw::math::vpu::GetVector3_Zero();  // :1302

        VecFloat lSmallestArea = rw::math::vpu::GetVecFloat_Zero();            // :1304
        const Vector3 lOriginalBaseLineVec(lCentreLineVec.Y(), -lCentreLineVec.X(), rw::math::vpu::GetVecFloat_Zero());   // :1305
        Vector3 lBaseLineVec = lOriginalBaseLineVec;                           // :1306
        static u32 KU_NUM_BOUNDING_BOX_ITERATIONS = 16;                        // :1307, 0x82F30E64
        const VecFloat lRotateStep = rw::math::vpu::DegToRad(VecFloat(90.0f)) / VecFloat(static_cast<f32>(KU_NUM_BOUNDING_BOX_ITERATIONS));   // :1308
        VecFloat lRotation = rw::math::vpu::GetVecFloat_Zero();                // :1309
        Matrix44Affine lRotationAroundZMatrix;                                 // :1310
        const VecFloat lIdealAspectRatio = VecFloat(mfIdealAspectRatio);       // :1311

        for (u32 luIteration = 0; luIteration < KU_NUM_BOUNDING_BOX_ITERATIONS; ++luIteration)   // :1314
        {
            VecFloat lHeight;                                                  // :1316
            VecFloat lWidth;                                                   // :1317
            VecFloat lArea;                                                    // :1318

            lRotationAroundZMatrix = rw::math::vpu::Matrix44AffineFromZRotationAngle(lRotation);
            const Vector3 lPotentialBaseLineVec = rw::math::vpu::TransformVector(lOriginalBaseLineVec, lRotationAroundZMatrix);   // :1321
            const Vector3 lBaseLineNormal(-lPotentialBaseLineVec.GetY(), lPotentialBaseLineVec.GetX(), rw::math::vpu::GetVecFloat_Zero());   // :1322

            // The extreme points along the normal carry the base and the top line.
            VecFloat lDistance = rw::math::vpu::Dot(lBaseLineNormal, lFrustumPointsLightSpace[0]);   // :1328
            VecFloat lNearestDistance = lDistance;                             // :1329
            VecFloat lFurthestDistance = lDistance;                            // :1330
            Vector3 lNearestPoint = lFrustumPointsLightSpace[0];               // :1331
            Vector3 lFurthestPoint = lFrustumPointsLightSpace[0];              // :1332
            for (u32 luI = 1; luI < 8; ++luI)                                  // :1333
            {
                lDistance = rw::math::vpu::Dot(lBaseLineNormal, lFrustumPointsLightSpace[luI]);
                if (lDistance < lNearestDistance)
                {
                    lNearestDistance = lDistance;
                    lNearestPoint = lFrustumPointsLightSpace[luI];
                }
                if (lDistance > lFurthestDistance)
                {
                    lFurthestDistance = lDistance;
                    lFurthestPoint = lFrustumPointsLightSpace[luI];
                }
            }
            const Vector3 lBaseLineStart = lFurthestPoint;                     // :1350
            const Vector3 lTopLineStart = lNearestPoint;                       // :1351
            lHeight = lFurthestDistance - lNearestDistance;

            const Vector3 lSideLineRightVec = -lBaseLineNormal;                // :1357
            Vector3 lSideLineRightStart;                                       // :1358
            const Vector3 lSideLineLeftVec = lSideLineRightVec;                // :1359, one negation in ARTIST (0x827D9868)
            Vector3 lSideLineLeftStart;                                        // :1360

            // The extreme points across it carry the two side lines.
            const Vector3 lLineVec = lSideLineRightVec;                        // :1366
            const Vector3 lLineVecNormal(lLineVec.GetY(), -lLineVec.GetX(), lLineVec.GetZ());   // :1367
            VecFloat lLineD = rw::math::vpu::Dot(lLineVecNormal, lFrustumPointsLightSpace[0]);   // :1368
            VecFloat lMaxD = lLineD;                                           // :1369
            VecFloat lMinD = lLineD;                                           // :1370
            u32 luLeftPoint = 0;                                               // :1371
            u32 luRightPoint = 0;                                              // :1372
            for (u32 luI = 1; luI < 8; ++luI)                                  // :1373
            {
                lLineD = rw::math::vpu::Dot(lLineVecNormal, lFrustumPointsLightSpace[luI]);
                if (lLineD > lMaxD)
                {
                    lMaxD = lLineD;
                    luRightPoint = luI;
                }
                else if (lLineD < lMinD)
                {
                    lMinD = lLineD;
                    luLeftPoint = luI;
                }
            }
            lSideLineRightStart = lFrustumPointsLightSpace[luRightPoint];
            lSideLineLeftStart = lFrustumPointsLightSpace[luLeftPoint];
            lWidth = lMaxD - lMinD;

            lArea = lHeight * lWidth;
            if (mbOptimiseForIdealAspectRatio)
            {
                const VecFloat lAspectRatio = rw::math::vpu::Max(lWidth, lHeight) / rw::math::vpu::Min(lWidth, lHeight);   // :1398
                VecFloat lAspectScore = rw::math::vpu::Abs(rw::math::vpu::Max(lIdealAspectRatio, lAspectRatio)
                                                         / rw::math::vpu::Min(lIdealAspectRatio, lAspectRatio)) - rw::math::vpu::GetVecFloat_One();   // :1401
                lAspectScore = rw::math::vpu::Clamp((lAspectScore - K_VECFLOAT_ZEROPOINTTWOFIVE) * K_VECFLOAT_ONE_OVER_ZEROPOINTSEVENFIVE,
                                                    rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One());
                lArea *= rw::math::vpu::GetVecFloat_One() + lAspectScore;
            }

            if (luIteration == 0 || lArea < lSmallestArea)                     // :1409
            {
                lSmallestArea = lArea;
                lBaseLineVec = lPotentialBaseLineVec;
                lBestBoxBaseLineStart = lBaseLineStart;
                lBestBoxTopLineStart = lTopLineStart;
                lBestBoxSideLineRightVec = lSideLineRightVec;
                lBestBoxSideLineRightStart = lSideLineRightStart;
                lBestBoxSideLineLeftVec = lSideLineLeftVec;
                lBestBoxSideLineLeftStart = lSideLineLeftStart;
            }
            lRotation += lRotateStep;
        }

        laBestBoxPoints[0] = _LineIntersection2d(lBestBoxBaseLineStart, lBaseLineVec, lBestBoxSideLineLeftStart, lBestBoxSideLineLeftVec);   // :1428
        laBestBoxPoints[1] = _LineIntersection2d(lBestBoxBaseLineStart, lBaseLineVec, lBestBoxSideLineRightStart, lBestBoxSideLineRightVec);
        laBestBoxPoints[2] = _LineIntersection2d(lBestBoxTopLineStart, lBaseLineVec, lBestBoxSideLineRightStart, lBestBoxSideLineRightVec);
        laBestBoxPoints[3] = _LineIntersection2d(lBestBoxTopLineStart, lBaseLineVec, lBestBoxSideLineLeftStart, lBestBoxSideLineLeftVec);

        const VecFloat lHeight = rw::math::vpu::Magnitude(laBestBoxPoints[0] - laBestBoxPoints[1]);   // :1436
        const VecFloat lWidth = rw::math::vpu::Magnitude(laBestBoxPoints[0] - laBestBoxPoints[3]);    // :1437
        if (mbPreferShortAndFatProjection && lWidth > lHeight)                 // :1447
        {
            // The four assignments of :1450..:1453; DWARF lists no local for the held corner.
            const Vector4 lTemp = laBestBoxPoints[0];
            laBestBoxPoints[0] = laBestBoxPoints[1];
            laBestBoxPoints[1] = laBestBoxPoints[2];
            laBestBoxPoints[2] = laBestBoxPoints[3];
            laBestBoxPoints[3] = lTemp;
        }

        Vector4 lVecU;                                                         // :1460
        Vector4 lVecV;                                                         // :1461
        static bool sbCentreBox = true;                                        // :1463, 0x82F30E60
        if (sbCentreBox)
        {
            lVecU = (laBestBoxPoints[0] + laBestBoxPoints[1] + laBestBoxPoints[2] + laBestBoxPoints[3]) * VecFloat(0.25f);   // 0x82003F40
        }
        else
        {
            lVecU = (laBestBoxPoints[2] + laBestBoxPoints[3]) * VecFloat(0.5f);
        }

        const Matrix44 lTransformT1(                                           // :1472
            Vector4(rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(-lVecU.GetX(), -lVecU.GetY(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One()));

        lVecV = rw::math::vpu::Normalize(laBestBoxPoints[2] - laBestBoxPoints[3]);
        static f32 XMult[4] = { -1.0f, 0.0f,  0.0f, -1.0f };                   // :1482, 0x82F30E50
        static f32 YMult[4] = {  0.0f, 1.0f, -1.0f,  0.0f };                   // :1483, 0x82F30E40
        const Matrix44 lTransformR(                                            // :1485
            Vector4(lVecV.GetX() * XMult[0] + lVecV.GetY() * YMult[0], lVecV.GetX() * XMult[1] + lVecV.GetY() * YMult[1],
                    rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(lVecV.GetX() * XMult[2] + lVecV.GetY() * YMult[2], lVecV.GetX() * XMult[3] + lVecV.GetY() * YMult[3],
                    rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One()));
        const Matrix44 lTransformT1xR = lTransformT1 * lTransformR;            // :1492

        lVecU = laBestBoxPoints[0] * lTransformT1xR;                           // :1495
        const Matrix44 lTransformS2(                                           // :1496
            Vector4(rw::math::vpu::GetVecFloat_One() / lVecU.GetX(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One() / lVecU.GetY(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero()),
            Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One()));
        lTsmBBInfo.mBestFitMatrix = lTransformT1xR * lTransformS2;             // :1502

        if (lTsmBBInfo.mbInvertCullMode)                                       // :1505
        {
            const Matrix44 lTransformInvertCullMode(                           // :1507
                Vector4(-rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
                Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero()),
                Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero()),
                Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One()));
            lTsmBBInfo.mBestFitMatrix = lTsmBBInfo.mBestFitMatrix * lTransformInvertCullMode;
        }

        lTsmBBInfo.mLightToWorldView = rw::math::vpu::Inverse(lTsmBBInfo.mWorldToLightView);   // :1516
        ComputeOptimalViewVolume(lFrustum, lTsmBBInfo.mLightToWorldView, maFrustum[luMapIndex], lFrustumPoints, lFrustumPointsLightSpace);   // :1519

        Matrix44 lIdentity = rw::math::vpu::GetMatrix44_Identity();            // :1523
        Matrix44 lTestMatrixRxT1 = lTransformR * lTransformT1;                 // :1524
        const Matrix44* lpMatrices[6] =                                        // :1525
        {
            &lIdentity,
            &lTransformT1,
            &lTransformT1xR,
            &lTsmBBInfo.mBestFitMatrix,
            &lTransformR,
            &lTestMatrixRxT1,
        };
        static s32 siBoxMatrixIndex = 5;                                       // :1534, 0x82F30E3C

        if (mbUpdateDebugRender)                                               // :1536
        {
            const Matrix44 lLightToWorld = rw::math::vpu::Inverse(lWorldToLight);   // :1538
            const Vector3 lZOffset(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), lFrustumPointsLightSpace3d[0].GetZ());   // :1539
            BoundingBoxDebugRenderInfo& lDebugInfo = gBoundingBoxDebugRenderInfo[luMapIndex];   // :1540

            lDebugInfo.mLightFrustum = maFrustum[luMapIndex];
            lDebugInfo.mCameraFrustum = lFrustum;

            for (u32 luI = 0; luI < 4; ++luI)                                  // :1547
            {
                lDebugInfo.maBoxPointsWorld[luI] = rw::math::vpu::TransformPoint(
                    Vector3((laBestBoxPoints[luI] / laBestBoxPoints[luI].GetW()).GetVector()) + lZOffset, lLightToWorld);
                lDebugInfo.maBoxPointsSquare[luI] = rw::math::vpu::TransformPoint(
                    Vector3(((laBestBoxPoints[luI] * *lpMatrices[siBoxMatrixIndex])
                             / (laBestBoxPoints[luI] * *lpMatrices[siBoxMatrixIndex]).GetW()).GetVector()) + lZOffset, lLightToWorld);
            }

            lDebugInfo.mSideLineStart[0] = rw::math::vpu::TransformPoint(lBestBoxSideLineLeftStart + lZOffset, lLightToWorld);   // :1553
            lDebugInfo.mSideLineEnd[0]   = rw::math::vpu::TransformPoint(lBestBoxSideLineLeftStart + lBestBoxSideLineLeftVec + lZOffset, lLightToWorld);
            lDebugInfo.mSideLineStart[1] = rw::math::vpu::TransformPoint(lBestBoxSideLineRightStart + lZOffset, lLightToWorld);
            lDebugInfo.mSideLineEnd[1]   = rw::math::vpu::TransformPoint(lBestBoxSideLineRightStart + lBestBoxSideLineRightVec + lZOffset, lLightToWorld);
            lDebugInfo.mBaseLineStart[0] = rw::math::vpu::TransformPoint(lBestBoxBaseLineStart + lZOffset, lLightToWorld);
            lDebugInfo.mBaseLineEnd[0]   = rw::math::vpu::TransformPoint(lBestBoxBaseLineStart + lBaseLineVec + lZOffset, lLightToWorld);
            lDebugInfo.mBaseLineStart[1] = rw::math::vpu::TransformPoint(lBestBoxTopLineStart + lZOffset, lLightToWorld);
            lDebugInfo.mBaseLineEnd[1]   = rw::math::vpu::TransformPoint(lBestBoxTopLineStart + lBaseLineVec + lZOffset, lLightToWorld);
            lDebugInfo.mZOffset = lZOffset.GetZ();

            for (u32 luI = 0; luI < 8; ++luI)                                  // :1564
            {
                lDebugInfo.maFrustumPoints[luI] = lFrustumPoints[luI];
            }
            lDebugInfo.mfAspectRatio = rw::math::fpu::Max<f32>(lHeight.GetFloat(), lWidth.GetFloat())
                                     / rw::math::fpu::Min<f32>(lHeight.GetFloat(), lWidth.GetFloat());   // :1568
            lDebugInfo.mLightToWorld = lLightToWorld;
        }
    }

    // ========================================================================
    // BrnWorld::ShadowMap::ComputeOptimalViewVolume @0x827D8980
    //
    // Build the cascade's culling frustum as the tightest convex volume that
    // still contains every shadow receiver of lCameraFrustum, seen from the
    // light. Candidates, in the priority order the sort keeps:
    //
    //   1. sbAddLinePlanes: for each of the twelve sub-frustum edges, the plane
    //      through that edge containing the light direction (its light-space
    //      normal is cross(+Z, edge)). Accept only the supporting ones -- the
    //      whole point set must lie on ONE side (negating the plane when that
    //      side is the back one); a plane that cuts the set, or that every point
    //      is coplanar with, is dropped.
    //   2. sbAddOpposingPlanes: every source-frustum plane facing away from the
    //      light (NdotL < 0), scored 2 - NdotL so they sort behind the edges.
    //   3. sbAddNearClipPlane: the light's own near plane, scored 0.
    //   4. sbSortPlanes -> std::sort, then the first Min(count, 8) survive.
    //   5. sbClearPlanes: pad any unused slot with a never-culling plane.
    // ========================================================================
    void ShadowMap::ComputeOptimalViewVolume(const CgsGeometric::Frustum& lCameraFrustum,
                                             Matrix44Affine::InParam lLightToWorld,
                                             CgsGeometric::Frustum& lViewVolumeOut,
                                             const Vector3* laFrustumPoints,
                                             const Vector3* laFrustumPointsLightSpace)
    {
        CandidateViewVolumePlane laCandidatePlanes[32];                        // :1604
        u32 luNumCandidatePlanes = 0;                                          // :1605

        static bool sbAddLinePlanes = true;                                    // :1610, 0x82F30E39
        if (sbAddLinePlanes)
        {
            Vector3 lLineStartLight[12];                                       // :1614
            Vector3 lLineEndLight[12];                                         // :1615
            Vector3 lLineStartWorld[12];                                       // :1616
            Vector3 lLineEndWorld[12];                                         // :1617
            for (u32 luI = 0; luI < 12; ++luI)                                 // :1618
            {
                lLineStartLight[luI] = laFrustumPointsLightSpace[KA_FRUSTUM_VERT_LINE_INDICES[luI * 2]];
                lLineEndLight[luI]   = laFrustumPointsLightSpace[KA_FRUSTUM_VERT_LINE_INDICES[luI * 2 + 1]];
                lLineStartWorld[luI] = laFrustumPoints[KA_FRUSTUM_VERT_LINE_INDICES[luI * 2]];
                lLineEndWorld[luI]   = laFrustumPoints[KA_FRUSTUM_VERT_LINE_INDICES[luI * 2 + 1]];
            }

            Vector3Plus laPlanes[12];                                          // :1627
            for (u32 luI = 0; luI < 12; ++luI)                                 // :1628
            {
                const Vector3 lLineVec = lLineEndLight[luI] - lLineStartLight[luI];                    // :1630
                const Vector3 lLineVecNormalised = rw::math::vpu::Normalize(lLineVec);                 // :1631
                const Vector3 lPlaneNormalLight = rw::math::vpu::Cross(Vector3(0.0f, 0.0f, 1.0f), lLineVecNormalised);   // :1632
                const Vector3 lPlaneNormalWorld = rw::math::vpu::TransformVector(lPlaneNormalLight, lLightToWorld);      // :1636
                laPlanes[luI].SetVector3(lPlaneNormalWorld);
                laPlanes[luI].SetPlus(rw::math::vpu::Dot(lPlaneNormalWorld, lLineStartWorld[luI]));
            }

            for (u32 luI = 0; luI < 12; ++luI)                                 // :1644
            {
                bool lbPointsBehind = false;                                   // :1646
                bool lbPointsInFront = false;                                  // :1647
                const Vector3Plus& lPlane = laPlanes[luI];                     // :1648
                const Vector4& lPlaneVec4 = reinterpret_cast<const Vector4&>(lPlane);   // :1649

                VecFloat laDistances[8];                                       // :1652
                laDistances[0] = rw::math::vpu::Dot(lPlane.GetVector3(), laFrustumPoints[0]) - lPlaneVec4.GetW();
                laDistances[1] = rw::math::vpu::Dot(lPlane.GetVector3(), laFrustumPoints[1]) - lPlaneVec4.GetW();
                laDistances[2] = rw::math::vpu::Dot(lPlane.GetVector3(), laFrustumPoints[2]) - lPlaneVec4.GetW();
                laDistances[3] = rw::math::vpu::Dot(lPlane.GetVector3(), laFrustumPoints[3]) - lPlaneVec4.GetW();
                laDistances[4] = rw::math::vpu::Dot(lPlane.GetVector3(), laFrustumPoints[4]) - lPlaneVec4.GetW();
                laDistances[5] = rw::math::vpu::Dot(lPlane.GetVector3(), laFrustumPoints[5]) - lPlaneVec4.GetW();
                laDistances[6] = rw::math::vpu::Dot(lPlane.GetVector3(), laFrustumPoints[6]) - lPlaneVec4.GetW();
                laDistances[7] = rw::math::vpu::Dot(lPlane.GetVector3(), laFrustumPoints[7]) - lPlaneVec4.GetW();

                VecFloat lMinDist = rw::math::vpu::Min(laDistances[0], laDistances[1]);   // :1662
                lMinDist = rw::math::vpu::Min(lMinDist, laDistances[2]);
                lMinDist = rw::math::vpu::Min(lMinDist, laDistances[3]);
                lMinDist = rw::math::vpu::Min(lMinDist, laDistances[4]);
                lMinDist = rw::math::vpu::Min(lMinDist, laDistances[5]);
                lMinDist = rw::math::vpu::Min(lMinDist, laDistances[6]);
                lMinDist = rw::math::vpu::Min(lMinDist, laDistances[7]);

                VecFloat lMaxDist = rw::math::vpu::Max(laDistances[0], laDistances[1]);   // :1670
                lMaxDist = rw::math::vpu::Max(lMaxDist, laDistances[2]);
                lMaxDist = rw::math::vpu::Max(lMaxDist, laDistances[3]);
                lMaxDist = rw::math::vpu::Max(lMaxDist, laDistances[4]);
                lMaxDist = rw::math::vpu::Max(lMaxDist, laDistances[5]);
                lMaxDist = rw::math::vpu::Max(lMaxDist, laDistances[6]);
                lMaxDist = rw::math::vpu::Max(lMaxDist, laDistances[7]);

                if (lMaxDist > K_VERY_SMALL)
                {
                    lbPointsInFront = true;
                }
                if (lMinDist < K_MINUS_VERY_SMALL)
                {
                    lbPointsBehind = true;
                }

                if (lbPointsBehind && !lbPointsInFront)                        // :1686
                {
                    laPlanes[luI] = (-Vector4(laPlanes[luI].GetVector())).GetVector();
                    laCandidatePlanes[luNumCandidatePlanes].mPlane = lPlane;
                    laCandidatePlanes[luNumCandidatePlanes].mScore = (luI < 4) ? K_LOW_PRIORITY : K_HIGH_PRIORITY;
                    luNumCandidatePlanes++;
                }
                else if (!lbPointsBehind && lbPointsInFront)
                {
                    laCandidatePlanes[luNumCandidatePlanes].mPlane = lPlane;
                    laCandidatePlanes[luNumCandidatePlanes].mScore = (luI < 4) ? K_LOW_PRIORITY : K_HIGH_PRIORITY;
                    luNumCandidatePlanes++;
                }
            }
        }

        const Vector3 lLightVector = rw::math::vpu::TransformVector(Vector3(0.0f, 0.0f, 1.0f), lLightToWorld);   // :1707
        static bool sbAddOpposingPlanes = true;                                // :1708, 0x82F30E38
        if (sbAddOpposingPlanes)
        {
            for (u32 luI = 0; luI < 6; ++luI)                                  // :1712
            {
                const rw::collision::Plane lPlane = lCameraFrustum.GetPlaneByIndex(luI);   // :1715
                const VecFloat lNDotL = rw::math::vpu::Dot(lPlane.GetNormal(), lLightVector);   // :1716
                if (lNDotL < rw::math::vpu::GetVecFloat_Zero())
                {
                    laCandidatePlanes[luNumCandidatePlanes].mPlane = reinterpret_cast<const Vector3Plus&>(lPlane);
                    laCandidatePlanes[luNumCandidatePlanes].mScore = rw::math::vpu::GetVecFloat_Two() - lNDotL;
                    luNumCandidatePlanes++;
                }
            }
        }

        static bool sbAddNearClipPlane = true;                                 // :1729, 0x82F30E37
        if (sbAddNearClipPlane)
        {
            Vector3Plus& lNearPlane = laCandidatePlanes[luNumCandidatePlanes].mPlane;   // :1732
            const Vector3 lLightPosWorldSpace = lLightToWorld.GetW();          // :1735
            const VecFloat lNearClip = VecFloat(mfShadowMapNearPlane);         // :1736
            lNearPlane.SetVector3(lLightVector);
            lNearPlane.SetPlus(lNearClip + rw::math::vpu::Dot(lLightPosWorldSpace, lLightVector));
            laCandidatePlanes[luNumCandidatePlanes].mScore = rw::math::vpu::GetVecFloat_Zero();
            luNumCandidatePlanes++;
        }

        static bool sbSortPlanes = true;                                       // :1745, 0x82F30E36
        if (sbSortPlanes)
        {
            std::sort(laCandidatePlanes, laCandidatePlanes + luNumCandidatePlanes);
        }

        u32 luNumPlanes = CgsNumeric::Min(luNumCandidatePlanes, 8u);           // :1750

        static bool sbClearPlanes = true;                                      // :1754, 0x82F30E35
        static Vector3Plus saClearPlanes[8] =                                  // :1755, 0x8300FCC0; 0x820CD6F8 == -1000000.0f
        {
            Vector3Plus( 0.0f,  1.0f,  0.0f, -1000000.0f),
            Vector3Plus( 0.0f, -1.0f,  0.0f, -1000000.0f),
            Vector3Plus( 1.0f,  0.0f,  0.0f, -1000000.0f),
            Vector3Plus(-1.0f,  0.0f,  0.0f, -1000000.0f),
            Vector3Plus( 0.0f,  0.0f,  1.0f, -1000000.0f),
            Vector3Plus( 0.0f,  0.0f, -1.0f, -1000000.0f),
            Vector3Plus( 0.0f,  1.0f,  0.0f, -1000000.0f),
            Vector3Plus( 0.0f, -1.0f,  0.0f, -1000000.0f),
        };
        if (sbClearPlanes)
        {
            for (u32 luI = luNumPlanes; luI < 8; ++luI)                        // :1768
            {
                laCandidatePlanes[luI].mPlane = saClearPlanes[luI];
            }
            luNumPlanes = 8;
        }
        else
        {
            if (luNumPlanes == 0)                                              // :1779
            {
                luNumPlanes = 1;
            }
        }
        for (u32 luI = luNumPlanes; luI < 8; ++luI)                            // :1783
        {
            laCandidatePlanes[luI].mPlane = laCandidatePlanes[luNumPlanes - 1].mPlane;
        }

        for (u32 luI = 0; luI < luNumPlanes; ++luI)                            // :1789
        {
            lViewVolumeOut.SetPlaneByIndex(luI, reinterpret_cast<const rw::collision::Plane&>(laCandidatePlanes[luI].mPlane));
        }
    }

    // BrnShadowMap.cpp:1922-1924 (DWARF). ARTIST folds all three into SetConstantsForEnvmap's literals (5.0f at 0x8200426C for
    // each distance, 1.0f at 0x82001C98 for the fade value and the fade ratio, 0.2f == (1 / 5) * 1 at 0x82004744); the PS3 build
    // divides the distance by itself for the ratio (0xA603D4), so the fade distance is zero.
    const f32 KAF_ENVMAP_DISTANCES[3]  = { 5.0f, 5.0f, 5.0f };
    const f32 KF_ENV_MAP_FADE_DISTANCE = 0.0f;
    const f32 KF_ENV_MAP_FADE_TO_VALUE = 1.0f;

    // BrnShadowMap.cpp:1926, X360 0x827C1AD0. SetConstants' c15 / c16 pair for the environment map pass.
    void ShadowMap::SetConstantsForEnvmap()
    {
        f32 lfFadeVar = 1.0f;                                                         // :1928
        if (rw::math::fpu::Abs(KAF_ENVMAP_DISTANCES[2] - KF_ENV_MAP_FADE_DISTANCE) > 0.001f)
        {
            lfFadeVar = KAF_ENVMAP_DISTANCES[2] / (KAF_ENVMAP_DISTANCES[2] - KF_ENV_MAP_FADE_DISTANCE);
        }
        Vector4 lConstants(KAF_ENVMAP_DISTANCES[0], KAF_ENVMAP_DISTANCES[1], KAF_ENVMAP_DISTANCES[2], lfFadeVar);   // :1933
        CgsGraphics::mShaderConstantTable.SetShaderConstantData(15u, lConstants);

        lConstants.SetX((KAF_ENVMAP_DISTANCES[0] + KAF_ENVMAP_DISTANCES[1]) * 0.5f);
        lConstants.SetY(KF_ENV_MAP_FADE_TO_VALUE);

        f32 lfBiasScale;                                                       // :1939
        {
            const f32 lfFrustumLength = mfShadowMapFarPlane - mfShadowMapNearPlane;   // :1942
            lfBiasScale = mfBiasFrustumLength / lfFrustumLength;
        }
        lConstants.SetZ(lfBiasScale);
        lConstants.SetW((1.0f / KAF_ENVMAP_DISTANCES[2]) * lfFadeVar);
        CgsGraphics::mShaderConstantTable.SetShaderConstantData(16u, lConstants);
    }

    // @0x827C1BB8. The debug interface is acquired before the selected map type
    // is checked. Mode 1 consumes the TSM debug blob; mode 2 consumes the
    // bounding-box blob. Other type values publish no draws.
    void ShadowMap::DebugRender(u32 luShadowMapIndex) const
    {
        CgsDev::DebugInterface lDebugInterface;                                // :1966
        CgsDev::DebugRender& lDebugRender = lDebugInterface.GetRender();       // :1967

        switch (maShadowMapTypes[luShadowMapIndex])
        {
        case E_SHADOWMAP_TYPE_TSM:
        {
            const TsmDebugRenderInfo& lDebugInfo = gTsmDebugRenderInfo[luShadowMapIndex];   // :1978
            for (u32 luI = 0; luI < 4; ++luI)                                  // :1979
            {
                lDebugRender.DrawLine(lDebugInfo.maTrapezoidPointsWorld[luI], lDebugInfo.maTrapezoidPointsWorld[(luI + 1) % 4], static_cast<CgsDev::RGBA>(rw::RGBA(255, 255, 0, 255)));
                lDebugRender.DrawLine(lDebugInfo.maTrapezoidPoints2[luI], lDebugInfo.maTrapezoidPoints2[(luI + 1) % 4], static_cast<CgsDev::RGBA>(rw::RGBA(32, 32, 255, 255)));
            }
            for (u32 luI = 0; luI < 8; ++luI)                                  // :1986
            {
                lDebugRender.DrawCross(lDebugInfo.maFrustumPoints[luI], 2.0f, static_cast<CgsDev::RGBA>(rw::RGBA(255, 0, 0, 255)));
            }
            lDebugInfo.mCameraFrustum.DebugRender();
            lDebugRender.DrawLine(lDebugInfo.mCentreLineStart, lDebugInfo.mCentreLineEnd, static_cast<CgsDev::RGBA>(rw::RGBA(0, 255, 0, 255)));
            lDebugRender.DrawCross(lDebugInfo.mQ, 2.0f, static_cast<CgsDev::RGBA>(rw::RGBA(0, 0, 255, 255)));
            lDebugRender.DrawCross(lDebugInfo.mFocusLineCentrePoint, 2.0f, static_cast<CgsDev::RGBA>(rw::RGBA(255, 0, 255, 255)));
            for (u32 luI = 0; luI < 2; ++luI)                                  // :1999
            {
                lDebugRender.DrawLine(lDebugInfo.mSideLineStart[luI], lDebugInfo.mSideLineEnd[luI], static_cast<CgsDev::RGBA>(rw::RGBA(0, 128, 128, 255)));
                lDebugRender.DrawLine(lDebugInfo.mBaseLineStart[luI], lDebugInfo.mBaseLineEnd[luI], static_cast<CgsDev::RGBA>(rw::RGBA(128, 0, 128, 255)));
            }

            lDebugRender.DrawLine(rw::math::vpu::TransformPoint(Vector3(-20.0f, 0.0f, 0.0f), lDebugInfo.mLightToWorld),
                                  rw::math::vpu::TransformPoint(Vector3(20.0f, 0.0f, 0.0f), lDebugInfo.mLightToWorld),
                                  static_cast<CgsDev::RGBA>(rw::RGBA(64, 64, 128, 255)));   // :2007, 0x8207B9DC / 0x820CA5A8
            lDebugRender.DrawLine(rw::math::vpu::TransformPoint(Vector3(0.0f, -20.0f, 0.0f), lDebugInfo.mLightToWorld),
                                  rw::math::vpu::TransformPoint(Vector3(0.0f, 20.0f, 0.0f), lDebugInfo.mLightToWorld),
                                  static_cast<CgsDev::RGBA>(rw::RGBA(64, 64, 128, 255)));
            lDebugRender.DrawLine(rw::math::vpu::TransformPoint(Vector3(0.0f, 0.0f, -20.0f), lDebugInfo.mLightToWorld),
                                  rw::math::vpu::TransformPoint(Vector3(0.0f, 0.0f, 20.0f), lDebugInfo.mLightToWorld),
                                  static_cast<CgsDev::RGBA>(rw::RGBA(64, 64, 128, 255)));

            const Vector3 laLightSpaceSquare[4] =                              // :2017
            {
                Vector3(-1.0f, -1.0f, 0.0f),
                Vector3( 1.0f, -1.0f, 0.0f),
                Vector3( 1.0f,  1.0f, 0.0f),
                Vector3(-1.0f,  1.0f, 0.0f),
            };
            lDebugRender.DrawLine(rw::math::vpu::TransformPoint(laLightSpaceSquare[0], lDebugInfo.mLightToWorld),
                                  rw::math::vpu::TransformPoint(laLightSpaceSquare[1], lDebugInfo.mLightToWorld),
                                  static_cast<CgsDev::RGBA>(rw::RGBA(128, 64, 128, 255)));   // :2026
            lDebugRender.DrawLine(rw::math::vpu::TransformPoint(laLightSpaceSquare[1], lDebugInfo.mLightToWorld),
                                  rw::math::vpu::TransformPoint(laLightSpaceSquare[2], lDebugInfo.mLightToWorld),
                                  static_cast<CgsDev::RGBA>(rw::RGBA(128, 64, 128, 255)));
            lDebugRender.DrawLine(rw::math::vpu::TransformPoint(laLightSpaceSquare[2], lDebugInfo.mLightToWorld),
                                  rw::math::vpu::TransformPoint(laLightSpaceSquare[3], lDebugInfo.mLightToWorld),
                                  static_cast<CgsDev::RGBA>(rw::RGBA(128, 64, 128, 255)));
            lDebugRender.DrawLine(rw::math::vpu::TransformPoint(laLightSpaceSquare[3], lDebugInfo.mLightToWorld),
                                  rw::math::vpu::TransformPoint(laLightSpaceSquare[0], lDebugInfo.mLightToWorld),
                                  static_cast<CgsDev::RGBA>(rw::RGBA(128, 64, 128, 255)));
            break;
        }

        case E_SHADOWMAP_TYPE_BOUNDINGBOX:
        {
            const BoundingBoxDebugRenderInfo& lDebugInfo = gBoundingBoxDebugRenderInfo[luShadowMapIndex];   // :2040
            for (u32 luI = 0; luI < 4; ++luI)                                  // :2041
            {
                lDebugRender.DrawLine(lDebugInfo.maBoxPointsWorld[luI], lDebugInfo.maBoxPointsWorld[(luI + 1) % 4], static_cast<CgsDev::RGBA>(rw::RGBA(255, 255, 0, 255)));
                lDebugRender.DrawLine(lDebugInfo.maBoxPointsSquare[luI], lDebugInfo.maBoxPointsSquare[(luI + 1) % 4], static_cast<CgsDev::RGBA>(rw::RGBA(32, 32, 255, 255)));
            }
            for (u32 luI = 0; luI < 8; ++luI)                                  // :2048
            {
                lDebugRender.DrawCross(lDebugInfo.maFrustumPoints[luI], 2.0f, static_cast<CgsDev::RGBA>(rw::RGBA(255, 0, 0, 255)));
            }
            lDebugInfo.mCameraFrustum.DebugRender();
            lDebugRender.DrawLine(lDebugInfo.mCentreLineStart, lDebugInfo.mCentreLineEnd, static_cast<CgsDev::RGBA>(rw::RGBA(0, 255, 0, 255)));
            for (u32 luI = 0; luI < 2; ++luI)                                  // :2058
            {
                lDebugRender.DrawLine(lDebugInfo.mSideLineStart[luI], lDebugInfo.mSideLineEnd[luI], static_cast<CgsDev::RGBA>(rw::RGBA(0, 128, 128, 255)));
                lDebugRender.DrawLine(lDebugInfo.mBaseLineStart[luI], lDebugInfo.mBaseLineEnd[luI], static_cast<CgsDev::RGBA>(rw::RGBA(128, 0, 128, 255)));
            }

            lDebugRender.DrawLine(rw::math::vpu::TransformPoint(Vector3(-20.0f, 0.0f, 0.0f), lDebugInfo.mLightToWorld),
                                  rw::math::vpu::TransformPoint(Vector3(20.0f, 0.0f, 0.0f), lDebugInfo.mLightToWorld),
                                  static_cast<CgsDev::RGBA>(rw::RGBA(64, 64, 128, 255)));   // :2066, 0x8207B9DC / 0x820CA5A8
            lDebugRender.DrawLine(rw::math::vpu::TransformPoint(Vector3(0.0f, -20.0f, 0.0f), lDebugInfo.mLightToWorld),
                                  rw::math::vpu::TransformPoint(Vector3(0.0f, 20.0f, 0.0f), lDebugInfo.mLightToWorld),
                                  static_cast<CgsDev::RGBA>(rw::RGBA(64, 64, 128, 255)));
            lDebugRender.DrawLine(rw::math::vpu::TransformPoint(Vector3(0.0f, 0.0f, -20.0f), lDebugInfo.mLightToWorld),
                                  rw::math::vpu::TransformPoint(Vector3(0.0f, 0.0f, 20.0f), lDebugInfo.mLightToWorld),
                                  static_cast<CgsDev::RGBA>(rw::RGBA(64, 64, 128, 255)));

            static f32 sfAxisZOffset = 0.01f;                                  // :2076, 0x82F30E28
            const Vector3 laLightSpaceSquare[4] =                              // :2077
            {
                Vector3(-rw::math::vpu::GetVecFloat_One(), -rw::math::vpu::GetVecFloat_One(), lDebugInfo.mZOffset + VecFloat(sfAxisZOffset)),
                Vector3(rw::math::vpu::GetVecFloat_One(), -rw::math::vpu::GetVecFloat_One(), lDebugInfo.mZOffset + VecFloat(sfAxisZOffset)),
                Vector3(rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_One(), lDebugInfo.mZOffset + VecFloat(sfAxisZOffset)),
                Vector3(-rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_One(), lDebugInfo.mZOffset + VecFloat(sfAxisZOffset)),
            };
            lDebugRender.DrawLine(rw::math::vpu::TransformPoint(laLightSpaceSquare[0], lDebugInfo.mLightToWorld),
                                  rw::math::vpu::TransformPoint(laLightSpaceSquare[1], lDebugInfo.mLightToWorld),
                                  static_cast<CgsDev::RGBA>(rw::RGBA(128, 64, 128, 255)));   // :2086
            lDebugRender.DrawLine(rw::math::vpu::TransformPoint(laLightSpaceSquare[1], lDebugInfo.mLightToWorld),
                                  rw::math::vpu::TransformPoint(laLightSpaceSquare[2], lDebugInfo.mLightToWorld),
                                  static_cast<CgsDev::RGBA>(rw::RGBA(128, 64, 128, 255)));
            lDebugRender.DrawLine(rw::math::vpu::TransformPoint(laLightSpaceSquare[2], lDebugInfo.mLightToWorld),
                                  rw::math::vpu::TransformPoint(laLightSpaceSquare[3], lDebugInfo.mLightToWorld),
                                  static_cast<CgsDev::RGBA>(rw::RGBA(128, 64, 128, 255)));
            lDebugRender.DrawLine(rw::math::vpu::TransformPoint(laLightSpaceSquare[3], lDebugInfo.mLightToWorld),
                                  rw::math::vpu::TransformPoint(laLightSpaceSquare[0], lDebugInfo.mLightToWorld),
                                  static_cast<CgsDev::RGBA>(rw::RGBA(128, 64, 128, 255)));

            {
                char lacAspectRatioText[32];                                   // :2099
                CgsCore::SPrintf(lacAspectRatioText, 31, "AR : %.2f", lDebugInfo.mfAspectRatio);
                const Vector3 lTextPos = (lDebugInfo.maBoxPointsWorld[0] + lDebugInfo.maBoxPointsWorld[1]
                                        + lDebugInfo.maBoxPointsWorld[2] + lDebugInfo.maBoxPointsWorld[3]) * 0.25f /* 0x82003F40 */;   // :2101
                lDebugRender.DrawText(lTextPos, lacAspectRatioText, 16.0f /* 0x82004000 */, static_cast<CgsDev::RGBA>(rw::RGBA(255, 255, 255, 255)));
            }

            if (mbShowLightFrustumInDebugRender)
            {
                lDebugInfo.mLightFrustum.DebugRenderCustomPlanes();
            }
            break;
        }
        }
    }
}
