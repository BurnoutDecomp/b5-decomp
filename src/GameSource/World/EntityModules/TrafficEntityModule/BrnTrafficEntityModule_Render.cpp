// ============================================================================
// b5-decomp/src/GameSource/World/EntityModules/TrafficEntityModule/
//   BrnTrafficEntityModule_Render.cpp
//
// The TRAFFIC render leg, reconstructed from BURNOUT_X360_ARTIST.XEX:
//   BrnTraffic::TrafficEntityModule::PreDispatchUpdate     @ 0x8274D900   (EXPORT HOLE)
//   BrnTraffic::TrafficEntityModule::GenerateDispatchLists @ 0x8273B280
//   BrnTraffic::TrafficEntityModule::RenderTrafficCar      @ 0x82728B08   (3,252 ln)
//   BrnTraffic::TrafficEntityModule::RenderTrafficLightCoronas @ 0x8271EC80 (EXPORT HOLE; L3 2026-09-27)
//
// All three parameter lists are the DecFIGS DWARF's
// (dwarfdump/_compile/BrnTrafficUnity.cpp :19315 / :23926 / :23103), each cross-checked
// against the X360 call site and the callee prologue.
//
// The render model follows the ship, not the LegacySrc reference. The reference
// (BrnTrafficEntityModule.cpp:8497) is the structural key, mapping one-for-one onto ship
// pseudocode :633-656, but its IO contract is stale twice over: it computes visibility and LOD
// inline over a stack RenderSortInfo[600] where the ship splits that into PreDispatchUpdate ->
// Array<VehicleRenderInfo,64> -> WorldModule::CalculateVehicleLODs -> GenerateDispatchLists,
// and it submits through CgsGraphics::Model::Render where the ship uses
// DrawRenderable::AddToBin + DispatchList::Submit into the three dispatch lists (12 object /
// 19 opaque mesh / 20 transparent mesh). So this file mirrors BrnRaceCarEntityModule_Render.cpp:
// same packet shape, technique-bit scheme, instanced wheel draw and shadow-pass split.
//
// NAMED GATES, each with its blocker:
//   G2 a physical traffic car RENDERS: its wheels come from
//      TrafficPhysicsInfo::maWheelTransforms; its main-view blobby-shadow producer uses the
//      road-test normal/height and VehicleTypeRuntime bounds when PhysicsInfo is present;
//   G3 the glass-fracture reset + the damaged-vehicle budget leg;
//   G4 the detached-body-part override table;
//   G6 BrnBlobbyShadowBuffer::AddShadow -- main-view producer recovered from the ARTIST
//      VehicleTypeRuntime bounds, vehicle transform and optional physics road-test normal;
//   G7 RenderTrafficLightCoronas' replay-playback source (the serialiser at module +0x724C0).
// PreDispatchUpdate is otherwise real, including the FastBitArray duplicate suppression and the
// species-dispatched liveness predicate; GenerateDispatchLists submits vehicle coronas;
// RenderTrafficCar's entry gates, asset/spec resolution, paint colour, body transform, shader
// constants 20/21/22/23/24/26, body-part loop and wheel loop are real.
//
// THE FOUR "UNRECOVERED" .rodata CONSTANTS ARE NOW RECOVERED (2026-08-23, wheel-blur bug wave).
// unk_8300D000 (the constant-24 scale), unk_8300C9A0 / unk_8300C8F0 (the wheel-blur speed scale
// pair) and unk_8300CC60 (the blur technique threshold) do read zero in the shipped image, and
// this file was right that they are seeded by unnamed MSVC dyn-init thunks in 0x82C6xxxx that no
// per-function export carries. They were read out of the DECRYPTED XEX2 BASEFILE instead -- no
// .i64 walk needed: decrypt (devkit key) + de-"basic"-compress the basefile at load address
// 0x82000000, scan .text for the instruction that materialises each address, and follow the
// thunk's `lfs` to its .rodata literal. Per-constant evidence sits at each definition below.
// ============================================================================

#define CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS
#define CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.cpp"
#include "GameShared/GameClasses/Numeric/CgsBranchlessOperations.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#undef CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS

#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.h"

#include "GameShared/GameClasses/Graphics/CgsModel.h"                       // Model / Renderable / State
#include "GameShared/GameClasses/Graphics/CgsShaderConstants.h"             // ShaderConstantTable
#include "GameShared/GameClasses/Graphics/Dispatch/CgsDispatcher.h"         // DispatchFrame / DispatchBin / DispatchList
#include "GameShared/GameClasses/Graphics/Dispatch/CgsDispatcherCommands.h" // DrawRenderable::AddToBin
#include "GameShared/GameClasses/Core/CgsAssert.h"                          // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                  // CgsDev::Log::gpDebugPrint
#include "GameSource/World/ShadowMap/BrnShadowMap.h"                        // BrnWorld::ShadowMap
#include "SharedClasses/World/BrnVehicleGraphicsSpec.h"                     // BrnVehicle::GraphicsSpec
#include "SharedClasses/World/BrnWheelGraphicsSpec.h"                       // BrnWheel::GraphicsSpec
#include "SharedClasses/Traffic/BrnTrafficDataResourceType.h"               // TrafficData
#include "SharedClasses/Traffic/BrnTrafficVehicleType.h"                    // VehicleTypeData::muAssetId
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"                // CgsSceneManager::EntityId
#include "rw/math/vpu/matrix44affine_operation.h"                           // Mult / MakeRotationX/Y/Z
#include "rw/math/vpu/vector3_operation.h"                                  // GetVector3_YAxis
#include "GameShared/GameClasses/Graphics/CgsCamera.h"                     // CgsGraphics::Camera (RenderTrafficLightCoronas)
#include "SharedClasses/Traffic/BrnTrafficPvs.h"                           // Pvs::GetHullIndexForPoint / ForIndices (the same)

#include <algorithm>
#include <float.h>
#include <cmath>    // powf / sqrtf
#include <cstdlib>  // getenv / atoi ([tdef-upload] witness, opt-in)
#include <cstdio>
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule_Constants.h"
// The global runtime shader-constant register (X360 symbol mShaderConstantTable; bodied by
// the CgsShaderConstants TU). Same extern the sibling render TUs carry.
namespace CgsGraphics { extern ::ShaderConstantTable mShaderConstantTable; }

// [DIAG] the renderer's present counter -- BRN_FRAME_DUMP names its BMPs bb_<guPresentCount>.bmp,
// so a [tdef-upload] line stamped with it names the very frame file its upload is drawn in.
// NOT X360. Same extern BrnUpdateVehiclesJob.cpp carries.
namespace renderengine { extern u32 guPresentCount; }

// dword_82CDB4A0 -- "Graphics/Vehicles.../Wheels to Render", shipped value 4. It is
// DELIBERATELY NON-STATIC in BrnRaceCarEntityModule_Render.cpp because THIS function shares
// it (the console re-reads it at pseudocode :2218 and :2798), so it is declared, not
// re-minted, here.
extern s32 giWheelsToRender;

namespace BrnTraffic
{

// ============================================================================
// FILE-SCOPE CONSTANTS
// ============================================================================

// The console's wheel matrix / pointer stack arrays are four entries long, which is also
// the debug variable's upper bound (identical to the race car's KU_WHEELS_TO_RENDER_MAX).
static const s32 KI_TRAFFIC_WHEELS_TO_RENDER_MAX = 4;

// The verlet-offset array length shader constant 22 declares (128 registers). Same block the
// race car publishes; see the deliberate-deviation note at the publish site.
static const u32 KU_VERLET_OFFSET_COUNT = 128u;

// g_NullVerletOffsets -- the reference names this global verbatim
// (`SetShaderConstantArrayData( E_VERLET_OFFSETS, g_NullVerletOffsets )`). In the
// LegacySrc reference traffic never deformed and this all-zero block was the only one it published;
// the SHIP publishes the live TrafficPhysicsInfo::maSkinningOffsets_Scratch block for a
// deforming car (see the deforming arm in RenderTrafficCar) and this zero block is the PC
// backend's stand-in for "not published" on every other car (deviation noted at the site).
// Zero-initialised here, which is the value, not a stand-in.
static const Vector4 gaNullVerletOffsets[ KU_VERLET_OFFSET_COUNT ] = {};

// ---- the four unrecovered dyn-init constants (see the file banner) ----------------------
// ---- RECOVERED 2026-08-23 (wheel-blur bug wave) -----------------------------------------
// All four do read zero in the shipped image and ARE written by unnamed dyn-init thunks in
// 0x82C6xxxx that no per-function export carries -- so the old "unrecoverable without an .i64
// xref walk" note was half right. The missing half: the thunks are plainly visible in the
// DECRYPTED XEX2 BASEFILE. Decrypt (devkit key) + de-"basic"-compress the basefile at load
// address 0x82000000, scan .text for the instruction that materialises each .bss address, and
// follow the thunk's `lfs` to its .rodata literal. Each definition below carries its thunk.

// unk_8300D000 -- `lvx128 v0, r0, unk_8300D000 ; vmulfp128 v1, v118, v0` @ pseudocode :1291,
// i.e. constant 24 == lRearLights * splat(this).
// RECOVERED = 8.0f. Dyn-init thunk @0x82C66758:
//     lis r11,0x820C / lfs f0, flt_820BA8E0 (0x41000000 == 8.0f) / lis r11,0x8301 /
//     stfs f0,-0x10(r1) / lvlx v0,r0,r10 / addi r11,r11,0xD000 (-> 0x8300D000) /
//     vspltw v0,v0,0 / stvx128 v0,r0,r11 / blr
// The race car's positional twin (unk_82FAD990 -> flt_82004C88) also measures 8.0f; that
// agreement is now a CROSS-CHECK, not the evidence -- this global was read on its own.
// SubmitCoronasForVehicle supplies the rear-light vector before the draw pass.

// unk_8300C9A0 and 0x8300C8F0 (BrnWorld::KVF_BLURRED_WHEEL_VELOCITY_RECIP) -- the wheel-spin blur pair:
//   `vmulfp128 v124, v117, unk_8300C9A0` (v117 == Vehicle::GetSpeed())   @0x8272A9CC
//   `vmulfp128 v0,   v124, unk_8300C8F0` -> vminfp against 1.0f -> constant 25 lane X.
// RECOVERED:
//   unk_8300C9A0 = 3.3333333f  -- dyn-init @0x82C66C78 from flt_8205873C (0x40555555).
//        That is 1 / 0.3, i.e. metres-per-second -> radians-per-second for a 0.3 m traffic
//        wheel, which is what makes v124 an ANGULAR VELOCITY and lets it be compared against
//        the same 30 rad/s threshold the race car uses.
//   unk_8300C8F0 = 1.0f / 30.0f == 0.033333335f -- dyn-init @0x82C65C48, which READS
//        unk_8300CC60 back, divides flt_82001C98 (1.0f) by it and splats the quotient. It is
//        literally the reciprocal of the threshold below, so the product
//        (speed * 3.3333) * (1/30) is `angularVelocity / 30` -- the race car's divide,
//        strength-reduced to a multiply.

// 0x8300CC60 (BrnWorld::KVF_BLURRED_WHEEL_VELOCITY) -- `vcmpgtfp128. v0, unk_8300CC60, v124` @0x8272AA10: a wheel turning slower
// than this selects the non-blurred technique (the exact shape of the race car's
// test on its own copy).
// RECOVERED = 30.0f. Dyn-init thunk @0x82C65C20 from flt_820BA5E8 (0x41F00000 == 30.0f) --
// the SAME number, reached the same way, as the race car's unk_82FAD6F0 (flt_8201499C).
// WITH IT AT 0.0f THE TEST WAS `0 > 0`, FALSE, so lu8WheelTechnique never left 0 (the BLURRED
// variant) and every traffic wheel rendered blurred, parked cars included -- the traffic half
// of the reported "wheels in the junkyard are blurred" bug.

// ARTIST 0x82728D88 reads 0x820BA5E8 for replay speed. The two speed
// limits in the road-noise ramp are 30 and 100 mph multiplied by 0x82F31928.

// The wheel matrix products accumulate each XYZ coefficient over the right
// operand's rows. Translation starts with the right operand's translation.
static __vector4 MultiplyWheelBasisRow(__vector4 lvRow, const Matrix44Affine& lrRight)
{
    __vector4 lvResult = __vmulfp(__vspltw(lvRow, 0), lrRight.xAxis.mV);
    lvResult = __vmaddfp(__vspltw(lvRow, 1), lrRight.yAxis.mV, lvResult);
    return __vmaddfp(__vspltw(lvRow, 2), lrRight.zAxis.mV, lvResult);
}

static Matrix44Affine MultiplyWheelTransform(const Matrix44Affine& lrLeft,
                                             const Matrix44Affine& lrRight)
{
    Matrix44Affine lResult;
    lResult.xAxis.mV = MultiplyWheelBasisRow(lrLeft.xAxis.mV, lrRight);
    lResult.yAxis.mV = MultiplyWheelBasisRow(lrLeft.yAxis.mV, lrRight);
    lResult.zAxis.mV = MultiplyWheelBasisRow(lrLeft.zAxis.mV, lrRight);
    const __vector4 lvRow = lrLeft.wAxis.mV;
    __vector4 lvTranslation = __vmaddfp(__vspltw(lvRow, 0), lrRight.xAxis.mV, lrRight.wAxis.mV);
    lvTranslation = __vmaddfp(__vspltw(lvRow, 1), lrRight.yAxis.mV, lvTranslation);
    lResult.wAxis.mV = __vmaddfp(__vspltw(lvRow, 2), lrRight.zAxis.mV, lvTranslation);
    return lResult;
}

static Matrix44Affine ScaleWheelTransform(const Vector3& lrScale, const Matrix44Affine& lrTransform)
{
    Matrix44Affine lScale;
    const __vector4 lvZero = __vspltisw(0);
    lScale.xAxis.mV = __vrlimi(lvZero, lrScale.mV, 8, 0);
    lScale.yAxis.mV = __vrlimi(lvZero, lrScale.mV, 4, 0);
    lScale.zAxis.mV = __vrlimi(lvZero, lrScale.mV, 2, 0);
    lScale.wAxis.mV = lvZero;
    return MultiplyWheelTransform(lScale, lrTransform);
}

// DWARF BrnTrafficEntityModule.cpp:13722 `bool BrnTraffic::_CompareRenderInfos(const VehicleRenderInfo&,
// const VehicleRenderInfo&)` (file-local: the dump does not mark it extern; PS3 0x914494 names the
// parameters). std::sort takes it as a plain function pointer: ARTIST's instances are
// std::_Sort / _Median / _Med3 / ... <VehicleRenderInfo*, bool (__cdecl*)(const VehicleRenderInfo&,
// const VehicleRenderInfo&)> (e.g. 0x8274C3E8, 0x8272CC60), and PreDispatchUpdate passes the
// function's address in r6 (0x82708BF0, an unexported 32-byte leaf: lfs 4(r3) / lfs 4(r4) / fcmpu / blt).
static bool _CompareRenderInfos(const VehicleRenderInfo& lRenderInfo0, const VehicleRenderInfo& lRenderInfo1)
{
    return lRenderInfo0.mfDistanceSq < lRenderInfo1.mfDistanceSq;
}

// ============================================================================
// PreDispatchUpdate  @ 0x8274D900 (DWARF BrnTrafficEntityModule.cpp:13736)
//
// Keep the visible traffic vehicles that are inside the render cull radius and not about to die, nearest first,
// up to muMaxVehiclesToRender. The rendered-last-frame set drops an id seen twice. X360 only: in replay playback
// the vehicles come from the recorded frame. mLOD is written afterwards by WorldModule::CalculateVehicleLODs.
// ============================================================================
void
TrafficEntityModule::PreDispatchUpdate( const BrnTrafficIO::InputBuffer_PreDispatch* lpInput,
                                        BrnTrafficIO::OutputBuffer_PreDispatch* lpOutput )
{
    u32               luCount = lpInput->maTrafficEntityIds.GetLength();
    VehicleRenderInfo laRenderInfos[ 650 ];
    const Vector3&    lCameraPosition = lpInput->mCameraPosition;
    u32               luRenderInfoCount = 0;

    lpOutput->Clear();

    if ( !mbReplayPlayback )
    {
        mVehicleSoaData.mVehiclesRenderedLastFrame.UnSetAll();

        for ( u32 luIndex = 0; luIndex < luCount; ++luIndex )
        {
            u32 luVehicleIndex = lpInput->maTrafficEntityIds[ luIndex ].GetEntityIndex();

            if ( !mVehicleSoaData.mVehiclesRenderedLastFrame.IsBitSet( luVehicleIndex ) )
            {
                Vector3 lPosition    = GetVehicleTransform( luVehicleIndex ).Pos();
                f32     lfDistanceSq = rw::math::vpu::MagnitudeSquared( lPosition - lCameraPosition );

                if ( lfDistanceSq < mfRenderCullDistanceSq )
                {
                    mVehicleSoaData.mVehiclesRenderedLastFrame.SetBit( luVehicleIndex );

                    bool lbAboutToDie = false;
                    if ( GetVehicleSpecies( luVehicleIndex ) == Vehicle::E_SPECIES_STANDARD )
                    {
                        const Param* lpParam = GetParam( luVehicleIndex );
                        if ( lpParam->IsAlive() && lpParam->ShouldBeRemoved() )
                        {
                            lbAboutToDie = true;
                        }
                    }
                    else if ( GetVehicleSpecies( luVehicleIndex ) == Vehicle::E_SPECIES_STATIC )
                    {
                        const StaticTrafficParam* lpParam = GetStaticTrafficParamFromFullV( luVehicleIndex );
                        if ( lpParam->IsAlive() && lpParam->ShouldBeRemoved() )
                        {
                            lbAboutToDie = true;
                        }
                    }
                    else
                    {
                        CGS_ASSERT_STREAM_AT( GetVehicleSpecies( luVehicleIndex ) == Vehicle::E_SPECIES_TRAILER,
                                              "Unknown vehicle species for vehicle " << luVehicleIndex, CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 13912 );

                        u32 luCab = GetVehicle( luVehicleIndex )->GetCabIndex();
                        if ( luCab != 0xFFFF )
                        {
                            const Param* lpParam = GetParam( luCab );
                            if ( lpParam->IsAlive() && lpParam->ShouldBeRemoved() )
                            {
                                lbAboutToDie = true;
                            }
                        }
                    }

                    if ( !lbAboutToDie )
                    {
                        VehicleRenderInfo& lRenderInfo = laRenderInfos[ luRenderInfoCount ];

                        lRenderInfo.muEntityIndex = luVehicleIndex;
                        lRenderInfo.mfDistanceSq  = lfDistanceSq;
                        lRenderInfo.mLOD          = CgsGraphics::Model::E_STATE_LOD_0;

                        ++luRenderInfoCount;
                    }
                }
            }
        }
    }
    else
    {
        typedef CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES> TrafficBitArray;
        const TrafficBitArray* lpAliveVehicles = &mTrafficEntitySerialiser.GetStaticLayout()->mVehicleUpdateBits;
        CGS_ASSERT_AT( lpAliveVehicles != 0, "lpAliveVehicles", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 13944 );

        for ( TrafficBitArray::Iterator lItVehicle = lpAliveVehicles->Begin(); lItVehicle != 600; ++lItVehicle )
        {
            u32      luVehicleIndex = lItVehicle.GetIndex();
            Vector3  lPosition      = mTrafficEntitySerialiser.GetVehicleTransform( luVehicleIndex )->mTransform.Pos();
            VecFloat lfDistanceSq   = rw::math::vpu::MagnitudeSquared( lPosition - lCameraPosition );

            if ( lfDistanceSq < mfRenderCullDistanceSq )
            {
                CGS_ASSERT_AT( luRenderInfoCount < 650,   // cmplwi 0x28A at 0x8274E070
                               "luRenderInfoCount < (uint32_t)BrnWorld::KI_MAX_VISIBLE_TRAFFIC_ENTITIES", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 13959 );

                VehicleRenderInfo& lRenderInfo = laRenderInfos[ luRenderInfoCount ];

                lRenderInfo.muEntityIndex = luVehicleIndex;
                lRenderInfo.mfDistanceSq  = lfDistanceSq;
                lRenderInfo.mLOD          = CgsGraphics::Model::E_STATE_LOD_0;

                ++luRenderInfoCount;
            }
        }
    }

    if ( luRenderInfoCount > 0 )
    {
        u32 luVisibleCount = CgsNumeric::Min( luRenderInfoCount, muMaxVehiclesToRender );

        std::sort( laRenderInfos, laRenderInfos + luRenderInfoCount, _CompareRenderInfos );

        for ( u32 luIndex = 0; luIndex < luVisibleCount; ++luIndex )
        {
            lpOutput->maTrafficRenderInfos.Append( laRenderInfos[ luIndex ] );
        }
    }
}

// ============================================================================
// SubmitCoronasForVehicle  @ 0x82727BB0 (DWARF BrnTrafficEntityModule.cpp:14366)
//
// X360 only: replay playback reads the pose, the type and the light state from the recorded frame
// (0x82727D54..0x82727E2C).
// ============================================================================
void
TrafficEntityModule::SubmitCoronasForVehicle( BrnCoronaManager::BrnSubmissionInterface* lpCoronaSubmissionInterface,
                                              u32 luVehicle,
                                              Vector3 lCameraPosition,
                                              Vector3 /*lCameraDirection*/,
                                              Vector4& lFrontLights,
                                              Vector4& lRearLights )
{
    if ( mbTrafficIsHidden )
    {
        return;
    }

    Vector3 lCoronaDirection;
    CGS_ASSERT_AT( lpCoronaSubmissionInterface != 0, "lpCoronaSubmissionInterface != NULL", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 14525 );

    const TrafficPhysicsInfo* lpPhysicsInfo = 0;
    Matrix44Affine            lTransform;
    s32                       liModelId;
    f32                       lfHiBeamLightOpacity;
    f32                       lfIndicatorLightOpacity;
    f32                       lfSpotLightOpacity;
    bool                      lbShouldHaveBrakeLightsOn;
    bool                      lbShouldHaveLeftIndicatorOn;
    bool                      lbShouldHaveRightIndicatorOn;
    bool                      lbAlarmFlash;

    if ( !mbReplayPlayback )
    {
        const Vehicle* lpVehicle = GetVehicle( luVehicle );
        if ( !lpVehicle->HasEntity() )
        {
            return;
        }

        if ( lpVehicle->IsPhysical() )
        {
            lpPhysicsInfo = GetTrafficPhysicsInfoForVehicl( luVehicle );
            if ( lpPhysicsInfo->mbIsFatallyCrashing )
            {
                return;
            }
        }

        lTransform = GetVehicleTransform( luVehicle );
        liModelId  = lpVehicle->GetVehicleType();

        lfHiBeamLightOpacity    = 1.0f - lpVehicle->GetHeadlightWarmth();
        lfIndicatorLightOpacity = lpVehicle->GetIndicatorBulbWarmth();
        lfSpotLightOpacity      = rw::math::fpu::Clamp( 0.8f /* 0x820BA5B4 */ - lpVehicle->GetHeadlightWarmth(), 0.0f, 0.8f );

        lbShouldHaveBrakeLightsOn    = lpVehicle->AreBrakelightsOn();
        lbShouldHaveLeftIndicatorOn  = lpVehicle->IsLeftIndicatorOn();
        lbShouldHaveRightIndicatorOn = lpVehicle->IsRightIndicatorOn();
        lbAlarmFlash                 = lpVehicle->IsAlarmOn();
    }
    else
    {
        const BrnReplays::TrafficVehicleDataRecord* lpVehicleData = mTrafficEntitySerialiser.GetVehicleData( luVehicle );
        if ( lpVehicleData->miPhysicsIndex >= 0 )
        {
            lpPhysicsInfo = mTrafficEntitySerialiser.GetPhysicsInfo( lpVehicleData->miPhysicsIndex );
        }

        lTransform = mTrafficEntitySerialiser.GetVehicleTransform( luVehicle )->mTransform;
        liModelId  = lpVehicleData->muVehicleType;

        lfHiBeamLightOpacity    = 1.0f - ( ( lpVehicleData->muFlags & 1 ) == 1 ? 1.0f : 0.0f );
        lfIndicatorLightOpacity = 1.0f;
        lfSpotLightOpacity      = rw::math::fpu::Clamp( 0.8f /* 0x820BA5B4 */ - ( ( lpVehicleData->muFlags & 1 ) == 1 ? 1.0f : 0.0f ), 0.0f, 0.8f );

        lbShouldHaveBrakeLightsOn    = ( lpVehicleData->muFlags & 2 ) != 0;
        lbShouldHaveLeftIndicatorOn  = ( lpVehicleData->muFlags & 4 ) != 0;
        lbShouldHaveRightIndicatorOn = ( lpVehicleData->muFlags & 8 ) != 0;
        lbAlarmFlash                 = ( lpVehicleData->muFlags & 16 ) != 0;
    }

    // Double the coronas' size by the far end of the scaling range.
    VecFloat lfDistFromCamera = rw::math::vpu::Magnitude( lTransform.Pos() - lCameraPosition );
    VecFloat lfClampedDist    = rw::math::vpu::Max<VecFloat>( lfDistFromCamera - KF_CORONA_SCALE_DIST_AT_ONE, rw::math::vpu::GetVecFloat_Zero() );
    VecFloat lfSizeParam      = lfClampedDist * ( 1.0f / ( KF_CORONA_SCALE_DIST_AT_TWO - KF_CORONA_SCALE_DIST_AT_ONE ) );   // 0x820BE730
    VecFloat lfSizeScale      = rw::math::vpu::Lerp( rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Two(), lfSizeParam );
    f32      lfLightScale     = lfSizeScale;

    f32 lfBrakeLightOpacity        = 1.0f;
    f32 lfFrontRunningLightOpacity = 1.0f;
    f32 lfTailRunningLightOpacity  = 1.0f;

    bool lbShouldHaveRunningLightsOn = true;
    bool lbShouldHaveRearLightsOn    = true;

    if ( GetVehicleSpecies( luVehicle ) == Vehicle::E_SPECIES_STATIC )
    {
        if ( lbAlarmFlash )
        {
            lbShouldHaveRunningLightsOn  = false;
            lbShouldHaveRearLightsOn     = false;
            lbShouldHaveBrakeLightsOn    = false;
            lbShouldHaveLeftIndicatorOn  = false;
            lbShouldHaveRightIndicatorOn = false;
        }
        else
        {
            lbShouldHaveRunningLightsOn  = lbShouldHaveLeftIndicatorOn && ( luVehicle & 4 ) == 4;
            lbShouldHaveRearLightsOn     = lbShouldHaveLeftIndicatorOn;
            lbShouldHaveBrakeLightsOn    = lbShouldHaveLeftIndicatorOn;
            lbShouldHaveRightIndicatorOn = lbShouldHaveLeftIndicatorOn;
        }
    }

    if ( lbShouldHaveRunningLightsOn )
    {
        lRearLights.SetY( rw::math::vpu::GetVecFloat_One() );
    }
    if ( lbShouldHaveBrakeLightsOn )
    {
        lRearLights.SetX( rw::math::vpu::GetVecFloat_One() );
    }

    CgsResource::ResourcePtr<BrnPhysics::Deformation::StreamedDeformationSpec> lpPhysicsSpec(
        maTrafficVehiclePhysicsSpecs[ liModelId ].GetResourceHandle() );

    Matrix44Affine lHandlingToModelTransform = rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(
        lpPhysicsSpec->mCarModelSpaceToHandlingBodySpaceTransform );
    Matrix44Affine lTagPointToWorldMat = rw::math::vpu::Mult( lHandlingToModelTransform, lTransform );

    const BrnPhysics::Deformation::LocatorPointSpecList& lLightLocators = lpPhysicsSpec->GetLightLocators();
    u32 luTagPoint;
    s32 liNumLocators;

    if ( lpPhysicsInfo == 0 )
    {
        liNumLocators = lLightLocators.GetNumLocatorPoints();
    }
    else
    {
        liNumLocators = lpPhysicsInfo->miNumLightLocators;
    }

    for ( luTagPoint = 0; luTagPoint < static_cast<u32>( liNumLocators ); ++luTagPoint )
    {
        BrnPhysics::Deformation::ETagPointType leLocatorType;
        Vector3                                lLocatorPos;

        if ( lpPhysicsInfo != 0 )
        {
            CGS_ASSERT_AT( static_cast<s8>( lpPhysicsInfo->maLightTagPointTypes[ luTagPoint ] ) <= BrnPhysics::Deformation::E_TAGPOINT_COUNT,
                           "lpPhysicsInfo->maLightTagPointTypes[luTagPoint] <= BrnPhysics::Deformation::E_TAGPOINT_COUNT", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 14663 );
            leLocatorType = static_cast<BrnPhysics::Deformation::ETagPointType>( static_cast<s8>( lpPhysicsInfo->maLightTagPointTypes[ luTagPoint ] ) );
            lLocatorPos   = lpPhysicsInfo->maLightLocatorPositions[ luTagPoint ];
        }
        else
        {
            leLocatorType = lLightLocators.GetLocatorTy( luTagPoint );
            lLocatorPos   = lLightLocators.GetLocatorXf( luTagPoint )->Pos();
        }

        switch ( leLocatorType )
        {
        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_BRAKELEFT:
        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_BRAKERIGHT:
        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_BRAKECENTRE:
            if ( lbShouldHaveBrakeLightsOn )
            {
                Vector3 lCoronaPosition = rw::math::vpu::TransformPoint( lLocatorPos, lTagPointToWorldMat );
                lpCoronaSubmissionInterface->AddCorona( lCoronaPosition, -lTransform.At(), lfLightScale,
                                                        lfBrakeLightOpacity, eCoronaTypeTrafficBrakeLight );
            }
            break;

        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_INDICATORFRONTLEFT:
        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_INDICATORREARLEFT:
            if ( lbShouldHaveLeftIndicatorOn )
            {
                if ( leLocatorType == BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_INDICATORFRONTLEFT )
                {
                    lCoronaDirection = lTransform.At();
                }
                else
                {
                    lCoronaDirection = -lTransform.At();
                }

                Vector3 lCoronaPosition = rw::math::vpu::TransformPoint( lLocatorPos, lTagPointToWorldMat );
                lpCoronaSubmissionInterface->AddCorona( lCoronaPosition, lCoronaDirection, lfLightScale,
                                                        lfIndicatorLightOpacity, eCoronaTypeTrafficIndicator );
            }
            break;

        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_INDICATORFRONTRIGHT:
        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_INDICATORREARRIGHT:
            if ( lbShouldHaveRightIndicatorOn )
            {
                if ( leLocatorType == BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_INDICATORFRONTRIGHT )
                {
                    lCoronaDirection = lTransform.At();
                }
                else
                {
                    lCoronaDirection = -lTransform.At();
                }

                Vector3 lCoronaPosition = rw::math::vpu::TransformPoint( lLocatorPos, lTagPointToWorldMat );
                lpCoronaSubmissionInterface->AddCorona( lCoronaPosition, lCoronaDirection, lfLightScale,
                                                        lfIndicatorLightOpacity, eCoronaTypeTrafficIndicator );
            }
            break;

        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_FRONTRUNNINGLEFT:
        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_FRONTRUNNINGRIGHT:
            if ( lbShouldHaveRunningLightsOn )
            {
                Vector3 lCoronaPosition = rw::math::vpu::TransformPoint( lLocatorPos, lTagPointToWorldMat );
                lpCoronaSubmissionInterface->AddCorona( lCoronaPosition, lTransform.At(), lfLightScale,
                                                        lfFrontRunningLightOpacity, eCoronaTypeTrafficHeadLight );
                lpCoronaSubmissionInterface->AddCorona( lCoronaPosition, lTransform.At(), lfLightScale,
                                                        lfHiBeamLightOpacity, eCoronaTypeTrafficHeadLight );
                lFrontLights.SetY( 1.0f );
            }
            break;

        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_REARRUNNINGLEFT:
        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_REARRUNNINGRIGHT:
            if ( lbShouldHaveRearLightsOn )
            {
                Vector3 lCoronaPosition = rw::math::vpu::TransformPoint( lLocatorPos, lTagPointToWorldMat );
                lpCoronaSubmissionInterface->AddCorona( lCoronaPosition, -lTransform.At(), lfLightScale,
                                                        lfTailRunningLightOpacity, eCoronaTypeTrafficRearLight );
            }
            break;

        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_FRONTSPOTLEFT:
        case BrnPhysics::Deformation::E_TAGPOINT_LIGHTS_FRONTSPOTRIGHT:
            if ( lbShouldHaveRunningLightsOn )
            {
                Vector3 lCoronaPosition = rw::math::vpu::TransformPoint( lLightLocators.GetLocatorXf( luTagPoint )->Pos(),
                                                                         lTagPointToWorldMat );
                lpCoronaSubmissionInterface->AddCorona( lCoronaPosition, lTransform.At(), lfLightScale,
                                                        lfSpotLightOpacity, eCoronaTypeTrafficSpotlights );
            }
            break;
        }
    }
}

// ============================================================================
// GenerateDispatchLists  @ 0x8273B280
//
// Body read off the assembly @0x8273B280..0x8273B564 (the pseudocode renders the 52-argument
// RenderTrafficCar call as garbage), in the console's own order:
//   1. mCameraLastFrame = *lpBrnCamera            (Camera::operator= @0x8273B2C8, module +0x72890)
//   2. mFuzzyBehaviours.DEBUGSetLastCameraPos(pos) (the inlined `stvx128 v127, r29, 0x71870`)
//      -- BOTH before any gate.
//   3. return unless meState == E_STATE_RUNNING (lwz 0x300, cmpwi 1)
//                and meEmptyTrafficPoolState == IDLE (lwz 0x2FC, cmpwi 0)
//   4. assert lpInput (:14038), LockForRead
//   5. length = laTrafficRenderInfos.GetLength(); fetch + assert the four render handles
//      (:14049 frame / :14050 shadow map / :14055 blobby / :14060 coronas)
//   6. TWO stack Vector4[length] arrays, ZERO-FILLED (stvx + blkmov)
//   7. if (!lpShadowMap->IsRenderingShadowMap()) { StartMonitor(+0x72A38);
//         per-vehicle SubmitCoronasForVehicle(coronas, idx, &front[i], &rear[i], pos, dir);
//         StopMonitor; RenderTrafficLightCoronas(coronas, pos, dir); }
//   8. s32 liNumDamagedVehiclesRendered = 0  -- ONE counter for the whole loop
//   9. per-vehicle RenderTrafficCar(...)
//  10. UnlockForRead
// ============================================================================
void
TrafficEntityModule::GenerateDispatchLists( const BrnTrafficIO::InputBuffer_Dispatch* lpInput,
                                            const CgsContainers::Array< VehicleRenderInfo, 64u >& laTrafficRenderInfos,
                                            Vector4 lFogScattering,
                                            Vector4 lFogColourPlusWhiteLevel,
                                            Vector3 lCameraPosition,
                                            Vector3 lCameraDirection,
                                            s32 liModelOnlyDisplayList,
                                            s32 liOpaqueList,
                                            s32 liTransparentList,
                                            const BrnDirector::Camera::Camera& lBrnCamera )
{
    // Camera::operator= @0x8273B2C8, before the state gates: the culls and UpdateVehicles read its Pos row.
    mCameraLastFrame = lBrnCamera;
    mFuzzyBehaviours.DEBUGSetLastCameraPos(lCameraPosition);

    if ( meState != E_STATE_RUNNING )
    {
        return;
    }

    if ( meEmptyTrafficPoolState != E_EMPTYTRAFFICPOOLSTATE_IDLE )
    {
        return;
    }

    CGS_ASSERT_AT( lpInput != 0, "lpInput", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 14038 );
    lpInput->LockForRead();

    s32 liVisibleEntityCount = laTrafficRenderInfos.GetLength();

    CgsGraphics::DispatchFrame* lpDispatchFrame = lpInput->GetDispatchFrame();
    BrnWorld::ShadowMap*        lpShadowMap     = lpInput->GetShadowMap();
    Vector4                     laFrontLights[ 64 ];
    Vector4                     laRearLights[ 64 ];

    CGS_ASSERT_AT( lpDispatchFrame != 0, "lpDispatchFrame", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 14049 );
    CGS_ASSERT_AT( lpShadowMap != 0, "lpShadowMap", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 14050 );

    BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* lpBlobbyShadowRenderer = lpInput->GetBlobbyShadowBuffer();
    CGS_ASSERT_AT( lpBlobbyShadowRenderer != 0, "lpBlobbyShadowRenderer", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 14055 );

    BrnCoronaManager::BrnSubmissionInterface* lpCoronaSubmissionInterface = lpInput->GetCoronaSubmissionInterface();
    CGS_ASSERT_AT( lpCoronaSubmissionInterface != 0, "lpCoronaSubmissionInterface != NULL", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 14060 );

    const Vector4 lZero = rw::math::vpu::GetVector4_Zero();
    for ( s32 liEntity = 0; liEntity < liVisibleEntityCount; ++liEntity )
    {
        laFrontLights[ liEntity ] = lZero;
        laRearLights[ liEntity ]  = lZero;
    }

    if ( !lpShadowMap->IsRenderingShadowMap() )
    {
        CgsDev::PerfMonCpu::StartMonitor( miPerfMon_RenderCoronas_Vehicles );
        for ( s32 liEntityIdx = 0; liEntityIdx < liVisibleEntityCount; ++liEntityIdx )
        {
            SubmitCoronasForVehicle( lpCoronaSubmissionInterface,
                                     laTrafficRenderInfos[ liEntityIdx ].muEntityIndex,
                                     lCameraPosition, lCameraDirection,
                                     laFrontLights[ liEntityIdx ], laRearLights[ liEntityIdx ] );
        }
        CgsDev::PerfMonCpu::StopMonitor( miPerfMon_RenderCoronas_Vehicles );

        RenderTrafficLightCoronas( lpCoronaSubmissionInterface, lCameraPosition, lCameraDirection );
    }

    // One budget for the whole loop: RenderTrafficCar gives five damaged cars a frame the expensive path.
    s32 liNumDamagedVehiclesRendered = 0;
    for ( s32 liEntityIdx = 0; liEntityIdx < liVisibleEntityCount; ++liEntityIdx )
    {
        const VehicleRenderInfo& lRenderInfo = laTrafficRenderInfos[ liEntityIdx ];

        RenderTrafficCar( lpDispatchFrame,
                          lRenderInfo.muEntityIndex,
                          lCameraPosition,
                          lFogScattering,
                          lFogColourPlusWhiteLevel,
                          lpBlobbyShadowRenderer,
                          liModelOnlyDisplayList,
                          liOpaqueList,
                          liTransparentList,
                          lpShadowMap,
                          lRenderInfo.mLOD,
                          laFrontLights[ liEntityIdx ],
                          laRearLights[ liEntityIdx ],
                          &liNumDamagedVehiclesRendered );
    }

    lpInput->UnlockForRead();
}

// ============================================================================
// RenderTrafficLightCoronas  @ 0x8271EC80   (L3 RACEINTRO, 2026-09-27)
//
// The owner's report: "The races intro doesn't show the traffic light going green". A traffic light's lit lamps
// are its coronas, and this is the pass that submits them. It had no body and no call, so no traffic light ever
// lit up on the PC -- not the start light through the countdown, not a free-roam light cycling.
//
// DWARF BrnTrafficEntityModule.h :1845 (locals .cpp 3378..3425 on the PS3; the X360 tripwire cites .cpp:3359).
// A hole in the export set: read off the words 0x8271EC80..0x8271F290 with tools/re/ppcdis.py.
//   r3 this (r27) ; r4 lpCoronaSubmissionInterface (r15, spilled at 0x3EC) ; v1 lCameraPosition (v125) ;
//   v2 lCameraDirection (v124)
//   1. The light manager and the active-hull set: `lbzx +0x72520` -- live (0): &mTrafficLightManager (+0x53790)
//      and &mActiveHullsForLocalPlayer (+0x3EA9C); replay uses the corresponding frame members. The .cpp:3359 (0xD1F)
//      tripwire "lpTrafficLightManager".
//   2. PerfMonCpu::StartMonitor / StopMonitor (+0x72A30, then +0x72A34 around step 4): debug-only, left out.
//   3. Every ACTIVE hull (the Set's GetLength / operator[] tripwires, CgsSet.h:227 / :257 / :258):
//      lpHull = GetHull(id) (the BrnTrafficEntityModule.h:2229 tripwire), then RenderLightsForHull(lpHull,
//      &mpData->mTrafficLights, lpCoronaSubmissionInterface, lCameraPosition, lCameraDirection,
//      VecFloat(KF_RENDER_CULL_CORONA_DISTANCE_SQ)) (bl 0x8275DBF0 at 0x8271EE88): the lights in their own
//      states -- or, through an event countdown, in the countdown's.
//   4. The camera frustum's other hulls:
//      lCamera: mCameraLastFrame.CopyToCgsCamera (bl 0x8220AC48 at 0x8271EEC0), then
//        SetFarClipPlane(KF_RENDER_CULL_CORONA_DISTANCE), inlined as `stfs f0, 0x2E0(r1)` (camera +0x160) and
//        bl UpdatePerspectiveProjectionMatrix (0x8271EED4);
//      laFrustrumPoints: lCamera.GetFrustumPerspectiveVertices (bl 0x827E70E0 at 0x8271EEE0);
//      lFrustrumMin / lFrustrumMax start at {FLT_MAX x3, 0} / {-FLT_MAX x3, 0} (flt_820BA23C / flt_82035570, w
//        stored 0), then vminfp / vmaxfp with each of the eight points (0x8271EF34..0x8271EF4C);
//      mpData->mpPvs->GetHullIndexForPoint(lFrustrumMin, MinX, MinZ) and (lFrustrumMax, MaxX, MaxZ)
//        (bl 0x827106B8 at 0x8271EF74 / 0x8271EF98; both clamp into the grid);
//      for liHullZ = MinZ..MaxZ, liHullX = MinX..MaxX (cmpw, both inclusive):
//        the hull at GetHullIndexForIndices(liHullX, liHullZ) (inlined, the BrnTrafficPvs.h:188 tripwire);
//        lpHull = GetHull(it) (h:2229, BEFORE the set test);
//        when the hull is NOT active (CgsSet.h:332 Contains; Find bl 0x8270C598 at 0x8271F1C0 == -1):
//          RenderAllLightsToBeInStateForHull(lpHull, &mpData->mTrafficLights, 1 << E_TRAFFICLIGHTSTATE_GREEN
//          (li r6, 4 at 0x8271F244), lpCoronaSubmissionInterface, lCameraPosition, lCameraDirection,
//          VecFloat(KF_RENDER_CULL_CORONA_DISTANCE_SQ)) (bl 0x8275DE50 at 0x8271F25C).
//      So every light that no active hull simulates shows GREEN.
// ============================================================================
void
TrafficEntityModule::RenderTrafficLightCoronas( BrnCoronaManager::BrnSubmissionInterface* lpCoronaSubmissionInterface,
                                                Vector3 lCameraPosition,
                                                Vector3 lCameraDirection )
{
    // X360 only (0x8271ECAC..0x8271ED08): replay playback reads both from the recorded frame.
    const TrafficLightManager* lpTrafficLightManager;
    const ActiveHullSet*       lpActiveHulls;
    if ( !mbReplayPlayback )
    {
        lpTrafficLightManager = &mTrafficLightManager;
        lpActiveHulls         = &mActiveHullsForLocalPlayer;
    }
    else
    {
        lpTrafficLightManager = &mTrafficEntitySerialiser.GetStaticLayout()->mTrafficLightManager;
        lpActiveHulls         = &mTrafficEntitySerialiser.GetStaticLayout()->mActiveHullsForLocalPlayer;
    }
    CGS_ASSERT_AT( lpTrafficLightManager != 0, "lpTrafficLightManager", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 3359 );

    // The active hulls: the lights in their own states.
    CgsDev::PerfMonCpu::StartMonitor( miPerfMon_RenderCoronas_ActiveHulls );
    for ( u32 luActiveHull = 0; luActiveHull < lpActiveHulls->GetLength(); ++luActiveHull )
    {
        const Hull* lpHull = GetHull( ( *lpActiveHulls )[ luActiveHull ] );
        lpTrafficLightManager->RenderLightsForHull( lpHull, &mpData->mTrafficLights, lpCoronaSubmissionInterface,
                                                    lCameraPosition, lCameraDirection, KF_RENDER_CULL_CORONA_DISTANCE_SQ );
    }
    CgsDev::PerfMonCpu::StopMonitor( miPerfMon_RenderCoronas_ActiveHulls );

    // Every other hull in the camera frustum: all its lights GREEN.
    CgsDev::PerfMonCpu::StartMonitor( miPerfMon_RenderCoronas_InactiveHulls );

    Vector3             laFrustrumPoints[ 8 ];
    Vector3             lFrustrumMin;
    Vector3             lFrustrumMax;
    CgsGraphics::Camera lCamera;
    u32                 luIndex;

    mCameraLastFrame.CopyToCgsCamera( &lCamera );
    lCamera.SetFarClipPlane( KF_RENDER_CULL_CORONA_DISTANCE );
    lCamera.GetFrustumPerspectiveVertices( laFrustrumPoints );

    lFrustrumMin.Set( FLT_MAX, FLT_MAX, FLT_MAX );
    lFrustrumMax.Set( -FLT_MAX, -FLT_MAX, -FLT_MAX );
    for ( luIndex = 0; luIndex < 8; ++luIndex )
    {
        lFrustrumMin = rw::math::vpu::Min( lFrustrumMin, laFrustrumPoints[ luIndex ] );
        lFrustrumMax = rw::math::vpu::Max( lFrustrumMax, laFrustrumPoints[ luIndex ] );
    }

    s32 liHullIndexMinX;
    s32 liHullIndexMinZ;
    s32 liHullIndexMaxX;
    s32 liHullIndexMaxZ;
    mpData->mpPvs->GetHullIndexForPoint( lFrustrumMin, liHullIndexMinX, liHullIndexMinZ );
    mpData->mpPvs->GetHullIndexForPoint( lFrustrumMax, liHullIndexMaxX, liHullIndexMaxZ );

    for ( s32 liHullZ = liHullIndexMinZ; liHullZ <= liHullIndexMaxZ; ++liHullZ )
    {
        for ( s32 liHullX = liHullIndexMinX; liHullX <= liHullIndexMaxX; ++liHullX )
        {
            u32         luHullIndex = mpData->mpPvs->GetHullIndexForIndices( liHullX, liHullZ );
            const Hull* lpHull      = GetHull( luHullIndex );
            if ( !lpActiveHulls->Contains( static_cast<u16>( luHullIndex ) ) )
            {
                lpTrafficLightManager->RenderAllLightsToBeInStateForHull(
                    lpHull, &mpData->mTrafficLights, 1u << E_TRAFFICLIGHTSTATE_GREEN, lpCoronaSubmissionInterface,
                    lCameraPosition, lCameraDirection, KF_RENDER_CULL_CORONA_DISTANCE_SQ );
            }
        }
    }
    CgsDev::PerfMonCpu::StopMonitor( miPerfMon_RenderCoronas_InactiveHulls );
}

// ============================================================================
// RenderTrafficCar  @ 0x82728B08
//
// Submit ONE traffic car's body-part and wheel draws into the frame's vehicle lists.
//
// ---- THE PROLOGUE, READ OFF THE ASM (@0x82728B24..0x82728B98), NOT THE PSEUDOCODE ----
//   r3 this / r4 DispatchFrame (spilled arg_1C) / r5 luEntityIdx / r6 BlobbyShadowBuffer /
//   r7 liModelOnlyDisplayList (arg_6C) / r8 liOpaqueList (arg_74) / r9 liTransparentList
//   (arg_7C) / r10 ShadowMap; v1 -> v120 = lCameraPosition, v2 spilled to r1+0x980 =
//   lFogScattering, v3 -> v119 = lFogColourPlusWhiteLevel, v4 = lFrontLights,
//   v5 -> v118 = lRearLights; stack var_914 = lLOD, var_8EC = the shared budget pointer.
//   The DWARF (:23103) names every one of those and agrees exactly.
//
// ---- THE TWO ENTRY GATES ------------------------------------------------------------
//   `lbzx r9, r25, 0x725E8` @0x82728B80 -> module +468456 == mbTrafficIsHidden (DWARF :789).
//        Non-zero BAILS THE WHOLE FUNCTION (bne -> the epilogue).
//   `lbzx r11, r25, 0x72520` @0x82728BEC -> module +468256 selects the REPLAY-SERIALISER pose
//        source (BrnReplays::TrafficEntitySerialiser lives at +468160; the arm calls
//        GetVehicleData / GetPhysicsInfo / GetVehicleTransform on it).
//
// ---- THE LIVE ARM (@0x82728BF8 onward) ----------------------------------------------
//   GetVehicle(idx) -> flags byte at +5: bit0 (ALIVE) and bit1 must BOTH be set, else bail;
//   bit3 (PHYSICAL) -> GetTrafficPhysicsInfoForVehicl (asserting non-null, :15106) and the
//   "not physical" latch cleared. Then GetVehicleType, GetVehicleTransform,
//   GetPitch_Roll_Steering_WheelRot and GetSpeed in the original.
// ============================================================================
void
TrafficEntityModule::RenderTrafficCar( CgsGraphics::DispatchFrame* lpDispatchFrame,
                                       u32 luEntityIdx,
                                       Vector3 lCameraPosition,
                                       Vector4 lFogScattering,
                                       Vector4 lFogColourPlusWhiteLevel,
                                       BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* lpBlobbyShadowRenderer,
                                       s32 liModelOnlyDisplayList,
                                       s32 liOpaqueList,
                                       s32 liTransparentList,
                                       BrnWorld::ShadowMap* lpShadowMap,
                                       CgsGraphics::Model::State lLOD,
                                       Vector4 lFrontLights,
                                       Vector4 lRearLights,
                                       s32* lpiUpdatedNumDamagedVehiclesRendered )
{
    CGS_ASSERT( lpDispatchFrame != 0, "lpDispatchFrame" );
    CGS_ASSERT( lpShadowMap != 0, "lpShadowMap" );
    CGS_ASSERT( lpiUpdatedNumDamagedVehiclesRendered != 0,
                "lpiUpdatedNumDamagedVehiclesRendered" );

    // ---- entry gate 1: the whole function ---------------------------------
    if ( mbTrafficIsHidden )
    {
        return;
    }

    const Vehicle* lpVehicle = 0;
    const TrafficPhysicsInfo* lpPhysicsInfo = 0;
    bool lbNotPhysical;
    u32 luVehicleType;
    Matrix44Affine lBodyTransform;
    Vector4 lPitchRollSteerWheel;
    VecFloat lvfVehicleSpeed;

    // ARTIST 0x82728CFC..0x82728DE4. The signed slot and the physical
    // state bit are independent: the slot can be absent on a physical car.
    if (mbReplayPlayback)
    {
        const BrnReplays::TrafficVehicleDataRecord* lpVehicleData =
            mTrafficEntitySerialiser.GetVehicleData(luEntityIdx);
        const s8 liPhysicsIndex = lpVehicleData->miPhysicsIndex;
        if (liPhysicsIndex >= 0)
        {
            lpPhysicsInfo = mTrafficEntitySerialiser.GetPhysicsInfo(liPhysicsIndex);
            if (!lpPhysicsInfo)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("lpPhysicsInfo",
                    CGS_ASSERT_LOCATION("d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/"
                    "TrafficEntityModule/BrnTrafficEntityModule.cpp", 15125));
                CgsDev::Assert::EndAssert();
            }
        }
        luVehicleType = lpVehicleData->muVehicleType;
        const Matrix44Affine& lrRecordedTransform =
            mTrafficEntitySerialiser.GetVehicleTransform(luEntityIdx)->mTransform;
        lBodyTransform.xAxis.mV = lrRecordedTransform.xAxis.mV;
        lBodyTransform.yAxis.mV = lrRecordedTransform.yAxis.mV;
        lBodyTransform.zAxis.mV = lrRecordedTransform.zAxis.mV;
        lBodyTransform.wAxis.mV = lrRecordedTransform.wAxis.mV;
        lPitchRollSteerWheel.mV = __vspltisw(0);
        lvfVehicleSpeed = VecFloat(30.0f /* 0x820BA5E8 */);
        lbNotPhysical = (lpVehicleData->muFlags & BrnReplays::TrafficVehicleDataRecord::E_FLAG_NOT_PHYSICAL) != 0;
    }
    else
    {
        lpVehicle = GetVehicle(luEntityIdx);
        if (!lpVehicle || !lpVehicle->IsAlive() || (lpVehicle->GetFlags() & 0x02u) == 0u)
        {
            return;
        }

        lbNotPhysical = !lpVehicle->IsPhysical();
        if (!lbNotPhysical)
        {
            lpPhysicsInfo = GetTrafficPhysicsInfoForVehicl(luEntityIdx);
            CGS_ASSERT_AT(lpPhysicsInfo != 0, "lpPhysicsInfo", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 15106); // ARTIST .cpp:15106
        }
        luVehicleType = lpVehicle->GetVehicleType();
    }

    // ---- the asset id, the streamer gates, the two specs -------------------
    // Maps one-for-one onto ship pseudocode :633-656.
    CGS_ASSERT( mpData.HasMemoryResource(), "mpData" );
    const TrafficData* lpData = mpData.operator->();
    CGS_ASSERT( luVehicleType < lpData->muNumVehicleTypes,
                "lpVehicle->muVehicleType < mpData->muNumVehicleTypes" );

    const u32 luAssetId = static_cast< u32 >( lpData->mpaVehicleTypes[ luVehicleType ].muAssetId );

    // Unconditional, and BEFORE the loaded test: this is what feeds the streamer's 64-bit
    // per-asset rendering history, i.e. what makes an asset the module has been trying to draw
    // become a streaming priority. Skipping it would starve the very asset that is missing.
    mStreamer.NotifyAssetRenderedThisFrame( luAssetId );

    if ( !mStreamer.IsTrafficAssetLoaded( luAssetId ) || mbDEBUGDontRenderMeshes )
    {
        return;
    }

    const BrnVehicle::GraphicsSpec* lpGraphicsSpec      = mStreamer.GetGraphicsSpec( luAssetId );
    const BrnWheel::GraphicsSpec*   lpWheelGraphicsSpec = mStreamer.GetWheelGraphicsSpec( luAssetId );
    if ( lpGraphicsSpec == 0 || lpWheelGraphicsSpec == 0 )
    {
        return;
    }

    // ARTIST 0x82728EA8..0x82728EC0 binds a local alias from the resource handle.
    const CgsResource::ResourcePtr<BrnPhysics::Deformation::StreamedDeformationSpec> lpPhysicsSpec(
        static_cast<const CgsResource::BaseResourcePtr&>(maTrafficVehiclePhysicsSpecs[luVehicleType]));

    const CgsGraphics::Model* lpWheelModel = lpWheelGraphicsSpec->GetWheelModel();
    CGS_ASSERT_AT( lpWheelModel != 0, "lpWheelModel" , CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 15163);

    // ARTIST 0x82728EF8 retains this runtime record from the paint path through AddShadow. The
    // recovered producer reads its bbox offset, half-size and axle offsets before fog and draw.
    const VehicleTypeRuntime* lpVehicleTypeRuntime = GetVehicleTypeRuntime( luVehicleType );

    if (lpVehicle)
    {
        lBodyTransform = maVehicleTransforms[luEntityIdx];
        lPitchRollSteerWheel = lpVehicle->GetPitch_Roll_Steering_WheelRot();
        lvfVehicleSpeed = lpVehicle->GetSpeed();
    }
    const f32 lfPitch    = lPitchRollSteerWheel.mV.x;
    const f32 lfRoll     = lPitchRollSteerWheel.mV.y;
    const f32 lfSteering = lPitchRollSteerWheel.mV.z;
    const f32 lfWheelRot = lPitchRollSteerWheel.mV.w;

    const Matrix44Affine lBodyRollTransform =
        rw::math::vpu::Mult(
            rw::math::vpu::Mult( rw::math::vpu::MakeRotationX( lfPitch ),
                                 rw::math::vpu::MakeRotationZ( lfRoll ) ),
            lBodyTransform );

    // ---- the shadow-pass selector (identical to the race car's) ------------
    const bool lbShadowPass = lpShadowMap->IsRenderingShadowMap()
                           && lpShadowMap->IsUsingZOnlyRenderingPath();

    // ARTIST 827293B8..82729554: submit the main-view ground shadow.
    if (!lpShadowMap->IsRenderingShadowMap())
    {
        const Vector3 lOffset = lpVehicleTypeRuntime->GetBBoxOffset();
        const Vector3 lHalfSize = lpVehicleTypeRuntime->GetBBoxHalfSize();
        const Vector4 lAxles = lpVehicleTypeRuntime->GetCabPivot_TrailerPivot_BackAxle_FwdAxle();
        const __vector4 lOffsetZ = __vspltw(lOffset.mV, 2);
        const __vector4 lHalfZ = __vspltw(lHalfSize.mV, 2);
        __vector4 lPacked = __vrlimi(lAxles.mV, __vaddfp(lOffsetZ, lHalfZ), 8, 0);
        lPacked = __vrlimi(lPacked, __vsubfp(lOffsetZ, lHalfZ), 4, 0);
        CGS_ASSERT_AT(lOffset.mV.x < 0.1f, "Vehicle has asymmetric bounding box round Z", CGS_ARTIST_UNITY_BRNTRAFFICENTITYMODULE_CPP_FILE, 15187);
        const Vector4 lExtents(lPacked);
        const rw::math::vpu::VecFloat lWidth(__vspltw(lHalfSize.mV, 0));
        if (lbNotPhysical)
        {
            const rw::math::vpu::VecFloat lHeight(__vspltisw(0));
            lpBlobbyShadowRenderer->AddShadow(lBodyTransform, lExtents, lWidth, lHeight);
        }
        else if (lpPhysicsInfo != 0)
        {
            const __vector4 lNormal = lpPhysicsInfo->mvRoadTestNormal_HeightAboveRoad.mV;
            const __vector4 lForward = lBodyTransform.zAxis.mV;
            const __vector4 lNormalYZX = __vpermwi(lNormal, 0x63);
            const __vector4 lForwardYZX = __vpermwi(lForward, 0x63);
            __vector4 lRight = __vmulfp(lForward, lNormalYZX);
            lRight = __vnmsubfp(lForwardYZX, lNormal, lRight);
            lRight = __vpermwi(lRight, 0x63);
            __vector4 lNewForward = __vmulfp(lNormal, __vpermwi(lRight, 0x63));
            lNewForward = __vnmsubfp(lNormalYZX, lRight, lNewForward);
            lNewForward = __vpermwi(lNewForward, 0x63);
            const __vector4 lHeightVector = __vspltw(lNormal, 3);
            const __vector4 lUp = __vrlimi(__vspltisw(0), __vcfsx(__vspltisw(1), 0), 4, 0);
            Matrix44Affine lShadowTransform;
            lShadowTransform.xAxis.mV = lRight;
            lShadowTransform.yAxis.mV = lNormal;
            lShadowTransform.zAxis.mV = lNewForward;
            lShadowTransform.wAxis.mV = __vsubfp(lBodyTransform.wAxis.mV, __vmulfp(lUp, lHeightVector));
            lpBlobbyShadowRenderer->AddShadow(lShadowTransform, lExtents, lWidth,
                                               rw::math::vpu::VecFloat(lHeightVector));
        }
    }

    // ---- the deforming-vehicle arm: glass-fracture reset, the LIVE verlet block, the
    //      damaged-vehicle budget and the technique index (0x82729794..0x8272984C) ------------
    // G3 CLOSED 2026-09-02 (traffic-deformation wave). The console:
    //     if ( physicsInfo && physicsInfo->mbIsDeforming            // `lbz 0xFE5(info)`
    //          && *lpiUpdatedNumDamagedVehiclesRendered < 5 )
    //     {
    //         ++*lpiUpdatedNumDamagedVehiclesRendered;
    //         BrnTraffic::SetGlassFractureConstants( 0.0f, 1.0f, {0,0}, {0,0,0,0} ); // f31, f30, v127
    //         SetShaderConstantArrayData( 22, &physicsInfo->maSkinningOffsets_Scratch[0] ); // info+0x530
    //         SetShaderConstantData( 23, {0,0,0,0} );
    //         technique = shadow ? 3 : 0;
    //     }
    //     else
    //     {
    //         BrnTraffic::SetGlassFractureConstants( 0.0f, 1.0f, {0,0}, {0,0,0,0} );
    //         technique = shadow ? 2 : 1;
    //     }
    // The callee is the traffic module's OWN SetGlassFractureConstants @0x82714848 (not the
    // BrnWorld twin the old note named), bodied in
    // BrnTrafficEntityModule_ProcessDeformationData.cpp; mbIsDeforming is OR-accumulated by
    // HandleExternalResponses and the skinning offsets are copied by ProcessDeformationData
    // (both live), so the arm's three inputs all exist on this build now.
    //
    // The technique index is two bits, exactly the race car's scheme: bit 0 == "not
    // deforming", bit 1 == "shadow pass".
    Vector2 lv2NoFractureUVScale;
    lv2NoFractureUVScale.mV = __vspltisw(0);
    const Vector4 lv4NoFractureUVOffsets(__vspltisw(0));
    const bool lbDeforming = (lpPhysicsInfo != 0)
        && lpPhysicsInfo->mbIsDeforming
        && (*lpiUpdatedNumDamagedVehiclesRendered < 5);
    u8 lu8Technique;
    if ( lbDeforming )
    {
        ++*lpiUpdatedNumDamagedVehiclesRendered;
        SetGlassFractureConstants( 0.0f, 1.0f, lv2NoFractureUVScale, lv4NoFractureUVOffsets );

        CgsGraphics::mShaderConstantTable.SetShaderConstantArrayData(
            22, lpPhysicsInfo->maSkinningOffsets_Scratch);
        const Vector4 lv4DamageConstants(__vspltisw(0));
        CgsGraphics::mShaderConstantTable.SetShaderConstantData(23, lv4DamageConstants);
        lu8Technique = lbShadowPass ? 3u : 0u;
    }
    else
    {
        SetGlassFractureConstants( 0.0f, 1.0f, lv2NoFractureUVScale, lv4NoFractureUVOffsets );
        lu8Technique = lbShadowPass ? 2u : 1u;
    }

    // ---- shader constants 20 / 21: the paint ------------------------------
    // Both slots take the same vector on traffic (`vmr128 v1, v121` twice, pseudocode
    // :1284-:1288), unlike the race car, which publishes a separate pearlescent tint. The vector
    // is VehicleTypeRuntime::PickPaintColourForVehicle(luEntityIdx, numColours,
    // mpData->mpaPaintColours), seeded by the vehicle index so a parked car keeps its colour.
    const Vector4 lv4PaintColour = lpVehicleTypeRuntime->PickPaintColourForVehicle(
        luEntityIdx, lpData->GetNumPaintColours(), lpData->mpaPaintColours);
    CgsGraphics::mShaderConstantTable.SetShaderConstantData( 20, lv4PaintColour );
    CgsGraphics::mShaderConstantTable.SetShaderConstantData( 21, lv4PaintColour );

    // ---- shader constant 24: the self-illumination mask -------------------
    // `lvx128 v0, r0, unk_8300D000 ; vmulfp128 v1, v118, v0 ; SetShaderConstantData(24)`
    // (pseudocode :1289-:1294) with v118 == lRearLights, the 5th vector argument. Traffic derives
    // its lamp emission from the corona producer's out-vector, where the race car uses per-car
    // brake/reverse booleans, which is why the DWARF names the pair lFrontLights / lRearLights.
    // FLAG: the scale is one of this file's four unrecovered dyn-init constants; see its
    // declaration at the head of the file for the consequence.
    // FLAG: lFrontLights has no observed consumer in the reconstructed legs (only v5 is re-homed
    // at the prologue). Carried rather than dropped, because SubmitCoronasForVehicle writes both
    // and a leg inside one of the gates above presumably reads it. Do not delete it to silence
    // the warning.
    (void)lFrontLights;
    {
        const Vector4 lv4SelfIlluminationMask(__vmulfp(lRearLights.mV, KVF_SELFILLUMINATION_MULTIPLER.mV));
        CgsGraphics::mShaderConstantTable.SetShaderConstantData( 24, lv4SelfIlluminationMask );
    }

    // ---- shader constant 26: the per-car FOG blend ------------------------
    // The console inlines a powf (the vlogefp / vexptefp pair plus the polynomial refinement
    // over the .rodata coefficient vectors at 0x82000BD0..0x82000C20, pseudocode :700-:1177);
    // The existing scalar reconstruction below remains unverified against that VMX pipeline:
    //     t = powf( saturate( distance * scattering.x - scattering.y ), scattering.z )
    //         * scattering.w
    //     constant26 = { fogColour.xyz * t, 1 - t }        (`vrlimi128 v1, v13, 1, 0`)
    // The distance is camera -> car, which the race car receives ready-made and traffic
    // computes here from lCameraPosition (that is what v120 is for).
    {
        const f32 lfDX = lBodyTransform.wAxis.mV.x - lCameraPosition.mV.x;
        const f32 lfDY = lBodyTransform.wAxis.mV.y - lCameraPosition.mV.y;
        const f32 lfDZ = lBodyTransform.wAxis.mV.z - lCameraPosition.mV.z;
        const f32 lfCameraDistance = sqrtf( lfDX * lfDX + lfDY * lfDY + lfDZ * lfDZ );

        f32 lfBlend = lfCameraDistance * lFogScattering.mV.x - lFogScattering.mV.y;
        if ( lfBlend < 0.0f ) { lfBlend = 0.0f; }
        if ( lfBlend > 1.0f ) { lfBlend = 1.0f; }
        const f32 lfFog = powf( lfBlend, lFogScattering.mV.z ) * lFogScattering.mV.w;

        const Vector4 lv4Fog(lFogColourPlusWhiteLevel.mV.x * lfFog,
                             lFogColourPlusWhiteLevel.mV.y * lfFog,
                             lFogColourPlusWhiteLevel.mV.z * lfFog, 1.0f - lfFog);
        CgsGraphics::mShaderConstantTable.SetShaderConstantData( 26, lv4Fog );
    }

    // ========================================================================
    // THE BODY-PART LOOP
    //
    // G4 (detached parts). Before the loop the console builds a 128-slot lookup from part index
    // to detached-part record (pseudocode :1319-:1345, asserting luPartCount < 128 at :15368 and
    // luDetachedPartIndex < luPartCount at :15374) and, for a part that has a record, takes the
    // record's four matrix rows as the world matrix instead of composing the locator. BLOCKER:
    // the detached-part queue is TrafficPhysicsInfo::mDetachedPartQueue, which nothing on this
    // build ever fills -- detached parts are the deformation wave, not this one. A car with no
    // detached parts takes the composed path below, which is the console's own else-arm.
    // DELETE-WHEN traffic deformation lands.
    // ========================================================================
    {
        const u32 luPartCount = lpGraphicsSpec->muPartsCount;
        CGS_ASSERT( luPartCount < 128u, "luPartCount < 128" );

        for ( u32 luPartIdx = 0; luPartIdx < luPartCount; ++luPartIdx )
        {
            const CgsGraphics::Model* lpModel = lpGraphicsSpec->GetPartModel( luPartIdx );
            if ( lpModel == 0 )
            {
                continue;
            }
            const CgsGraphics::Model::State lePartLod = lLOD;
            if ( !lpModel->DoesStateExist( lePartLod ) )
            {
                continue;
            }

            // World matrix = partLocator * bodyRollTransform. The asm broadcasts each locator
            // row component (vspltw) and accumulates against the three body rotation rows,
            // seeding the translation row with the body translation -- i.e. exactly
            // rw::math::vpu::Mult with the LOCATOR on the left, the same order the race car's
            // body-part loop uses and the same order the reference spells.
            const Matrix44Affine lPartWorldMatrix =
                rw::math::vpu::Mult( lpGraphicsSpec->GetPartLocators()[ luPartIdx ],
                                     lBodyRollTransform );

            const CgsGraphics::Renderable* lpRenderable = lpModel->GetRenderable( lePartLod );
            CGS_ASSERT( lpRenderable != 0, "Missing renderable in a model" );
            if ( lpRenderable == 0 )
            {
                continue;
            }

            CgsGraphics::DispatchList* lpDispatchList =
                lpDispatchFrame->GetList( liModelOnlyDisplayList );
            CGS_ASSERT( lpDispatchList != 0, "lpDispatchList" );
            if ( lpDispatchList == 0 )
            {
                continue;
            }

            // Bind the part's world matrix for this draw's shader constants (the console's
            // `sub_822B33B8(&mShaderConstantTable, 0, ...)` at pseudocode :1501/:1675).
            CgsGraphics::mShaderConstantTable.SetShaderConstantData( 0, lPartWorldMatrix );

            const bool lbFirstInList = ( lpDispatchList->GetCount() & 0x7F ) == 0;

            lpDispatchFrame->GetBin().BeginPacket();
            if ( lbShadowPass )
            {
                // Shadow variant (pseudocode :1508): BOTH mesh lists are the OPAQUE one and
                // the draw is Z-only. Trailer bytes preZList 0xFF / preZTechnique 0 /
                // instanceCount 0 / excludeMeshBits 0 -- traffic has no damage-flag mask.
                CgsGraphics::DrawRenderable::AddToBin(
                    lpRenderable, lpDispatchFrame, lbFirstInList,
                    static_cast< s8 >( liOpaqueList ), static_cast< s8 >( liOpaqueList ),
                    1, lu8Technique, true,
                    0xFFu, 0u, 0, 0u );
            }
            else
            {
                // Camera variant (pseudocode :1682).
                CgsGraphics::DrawRenderable::AddToBin(
                    lpRenderable, lpDispatchFrame, lbFirstInList,
                    static_cast< s8 >( liOpaqueList ), static_cast< s8 >( liTransparentList ),
                    1, lu8Technique, false,
                    0xFFu, 0u, 0, 0u );
            }

            lpDispatchList->Submit( 0, lpDispatchFrame->GetBin().EndPacket() );
        }
    }

    // ARTIST 0x8272A984..0x8272B800, including the non-instanced wheel model path.
    const CgsGraphics::Model::State lWheelLOD =
        (lLOD > CgsGraphics::Model::E_STATE_LOD_1) ? lLOD : CgsGraphics::Model::E_STATE_LOD_1;
    if (!lpWheelModel->DoesStateExist(lWheelLOD))
        return;

    const __vector4 lvZero = __vspltisw(0);
    const __vector4 lvOne = __vcfsx(__vspltisw(1), 0);
    const __vector4 lvAngularVelocity = __vmulfp(lvfVehicleSpeed.mV,
        KVF_APPROX_WHEEL_RADIUS_RECIP.mV);
    const __vector4 lvBlur = __vminfp(__vmulfp(lvAngularVelocity,
        BrnWorld::KVF_BLURRED_WHEEL_VELOCITY_RECIP.mV), lvOne);
    const Vector4 lWheelBlur(__vrlimi(lvZero, lvBlur, 8, 0));
    CgsGraphics::mShaderConstantTable.SetShaderConstantData(25, lWheelBlur);

    unsigned int luCompare;
    __vcmpgtfpR(BrnWorld::KVF_BLURRED_WHEEL_VELOCITY.mV, lvAngularVelocity, &luCompare);
    u8 lu8WheelTechnique = (luCompare & 0x80u) ? 1u : 0u;

    Matrix44Affine laWheelTransforms[KI_TRAFFIC_WHEELS_TO_RENDER_MAX];
    const Matrix44Affine* lapWheelTransforms[KI_TRAFFIC_WHEELS_TO_RENDER_MAX] = {0, 0, 0, 0};
    Vector4 laWheelConstants[CgsGraphics::Model::KU_MAX_INSTANCES_PER_GROUP];
    for (u32 luEntry = 0; luEntry < CgsGraphics::Model::KU_MAX_INSTANCES_PER_GROUP; ++luEntry)
        laWheelConstants[luEntry].mV = lvZero;
    s32 liWheelCount = 0;
    u32 luWheelLimit = static_cast<u32>(giWheelsToRender);
    if (lpPhysicsInfo)
    {
        // Both live and replay physics records supply the same existence flags
        // at +0xFC8 and world-space transforms at +0xD30.
        for (u8 luWheel = 0; luWheel < luWheelLimit; ++luWheel)
        {
            if (!lpPhysicsInfo->mabWheelExists[luWheel])
                continue;

            const BrnPhysics::Deformation::WheelSpec* lpWheel = lpPhysicsSpec->GetWheelSpec(luWheel);
            laWheelTransforms[liWheelCount] =
                ScaleWheelTransform(lpWheel->mScale, lpPhysicsInfo->maWheelTransforms[luWheel]);
            lapWheelTransforms[liWheelCount] = &laWheelTransforms[liWheelCount];
            laWheelConstants[liWheelCount].mV = lWheelBlur.mV;
            ++liWheelCount;
            luWheelLimit = static_cast<u32>(giWheelsToRender);
        }
    }
    else
    {
        const __vector4 lvBiasedSpeed = __vmulfp(__vsubfp(lvfVehicleSpeed.mV,
            KVF_VEHICLE_MIN_ROAD_NOISE_SPEED.mV), KVF_VEHICLE_ROAD_NOISE_RANGE_RECIP.mV);
        const __vector4 lvMaxRoadNoise = __vmulfp(__vminfp(lvOne, __vmaxfp(lvZero, lvBiasedSpeed)),
            KVF_VEHICLE_ROAD_NOISE_AMPLITUDE_SCALE.mV);
        const __vector4 lvRoadUp = rw::math::vpu::GetVector3_YAxis().mV;

        // 0x8272AA4C reads the translation of the model-to-handling transform.
        const Matrix44Affine& lrModelToHandling = lpPhysicsSpec->mCarModelSpaceToHandlingBodySpaceTransform;
        const __vector4 lvSign = __vslw(__vspltisw(-1), __vspltisw(-1));
        Matrix44Affine lFrontWheel = MultiplyWheelTransform(
            rw::math::vpu::MakeRotationX(lfWheelRot + KAF_FRONT_WHEEL_ROTATION_OFFSET),
            rw::math::vpu::MakeRotationY(-lfSteering));
        Matrix44Affine lRearWheel = rw::math::vpu::MakeRotationX(lfWheelRot);
        lFrontWheel.wAxis.mV = __vxor(lrModelToHandling.wAxis.mV, lvSign);
        lRearWheel.wAxis.mV = lFrontWheel.wAxis.mV;
        lFrontWheel = MultiplyWheelTransform(lFrontWheel, lBodyTransform);
        lRearWheel = MultiplyWheelTransform(lRearWheel, lBodyTransform);

        for (u8 luWheel = 0; luWheel < luWheelLimit; ++luWheel)
        {
            const BrnPhysics::Deformation::WheelSpec* lpWheel = lpPhysicsSpec->GetWheelSpec(luWheel);
            // The effect RNG's vector draw advances once per wheel, even when
            // the road-noise amplitude is zero. The vertical offset is squared.
            const __vector4 lvUnitRandom = mEffectRand.RandomVecFloat().mV;
            const __vector4 lvSignedRandom = __vsubfp(__vaddfp(lvUnitRandom, lvUnitRandom), lvOne);
            const __vector4 lvNoise = __vmulfp(lvSignedRandom, lvMaxRoadNoise);
            const __vector4 lvWheelPosition =
                __vmaddfp(lvRoadUp, __vmulfp(lvNoise, lvNoise), lpWheel->mPosition.mV);

            Matrix44Affine lWheel = (luWheel < 2) ? lFrontWheel : lRearWheel;
            if ((luWheel & 1u) == 0)
            {
                const __vector4 lvNegativeOne = __vcfsx(__vspltisw(-1), 0);
                lWheel.xAxis.mV = __vmulfp(lWheel.xAxis.mV, lvNegativeOne);
                lWheel.zAxis.mV = __vmulfp(lWheel.zAxis.mV, lvNegativeOne);
            }
            lWheel = ScaleWheelTransform(lpWheel->mScale, lWheel);
            lWheel.wAxis.mV = __vaddfp(lWheel.wAxis.mV, MultiplyWheelBasisRow(lvWheelPosition, lBodyTransform));

            laWheelTransforms[luWheel] = lWheel;
            lapWheelTransforms[luWheel] = &laWheelTransforms[luWheel];
            laWheelConstants[luWheel].mV = lWheelBlur.mV;
            luWheelLimit = static_cast<u32>(giWheelsToRender);
        }

        // ARTIST 0x8272B268 always submits four in this arm. A smaller
        // debug count leaves null pointers in the instanced submission.
        liWheelCount = KI_TRAFFIC_WHEELS_TO_RENDER_MAX;
    }

    if (lbShadowPass)
        lu8WheelTechnique = 2;
    if (liWheelCount == 0)
        return;

    const bool lbInstancing = lpWheelModel->GetFlag(CgsGraphics::Model::E_FLAG_MODEL_USES_INSTANCE_SHADER);
    // The shader provider uploads five stream vectors for at most four
    // wheels. The main-view stack slot after the four held the half-size.
    if (lbInstancing && !lpShadowMap->IsRenderingShadowMap())
        laWheelConstants[KI_TRAFFIC_WHEELS_TO_RENDER_MAX].mV = lpVehicleTypeRuntime->GetBBoxHalfSize().mV;

    const s32 liDrawCount = lbInstancing ? 1 : liWheelCount;
    for (s32 liWheel = 0; liWheel < liDrawCount; ++liWheel)
    {
        if (!lbInstancing)
            CgsGraphics::mShaderConstantTable.SetShaderConstantData(25, laWheelConstants[liWheel]);

        const CgsGraphics::Renderable* lpWheelRenderable = lpWheelModel->GetRenderable(lWheelLOD);
        CGS_ASSERT(lpWheelRenderable != 0, "lpRenderable");
        CgsGraphics::DispatchList* lpWheelList = lpDispatchFrame->GetList(liModelOnlyDisplayList);
        CGS_ASSERT(lpWheelList != 0, "lpDispatchList");

        if (lbInstancing)
            CgsGraphics::Model::SetupShaderConstantsForInstancing(liWheelCount, lapWheelTransforms, laWheelConstants);
        else
            CgsGraphics::mShaderConstantTable.SetShaderConstantData(0, laWheelTransforms[liWheel]);

        const bool lbFirst = (lpWheelList->GetCount() & 0x7F) == 0;
        lpDispatchFrame->GetBin().BeginPacket();
        CgsGraphics::DrawRenderable::AddToBin(
            lpWheelRenderable, lpDispatchFrame, lbFirst,
            static_cast<s8>(liOpaqueList), static_cast<s8>(liTransparentList),
            lbInstancing ? 0 : 1, lu8WheelTechnique, lbShadowPass,
            0xFFu, 0u, lbInstancing ? liWheelCount : 0, 0u);
        lpWheelList->Submit(0, lpDispatchFrame->GetBin().EndPacket());
    }
}

}  // namespace BrnTraffic
