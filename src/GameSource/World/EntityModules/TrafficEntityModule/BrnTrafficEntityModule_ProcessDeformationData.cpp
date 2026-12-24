#include <xtl.h>
// ============================================================================
// BrnTrafficEntityModule_ProcessDeformationData.cpp -- the physics -> traffic DEFORMATION
// readback (traffic-deformation wave, 2026-09-02).
//
//   TrafficEntityModule::ProcessDeformationData   @0x8271DEB0 (883)   COMPLETE
//   BrnTraffic::SetGlassFractureConstants         @0x82714848 (53)    COMPLETE
//
// Source of truth: the X360 ARTIST asm (every offset below is the console's), the PS3 DecFIGS
// twin @0x960C84 for the signature and the two constant NAMES (its plain-AltiVec body is the
// same code: `vmaddfp` with a zero addend where the X360 has `vmulfp128`), and the DWARF for
// every member name. The LegacySrc reference predates traffic deformation and has no such function.
//
// WHAT IT DOES. The deformation system publishes, per frame and per deformable model, a
// parallel set of tables in DeformationOutputInterfaceForEntityModules -- skin (verlet)
// offsets, wheel physical states, light-locator tables -- plus a detached-part event queue and
// a glass smash/crack event queue. The race car's ReadUpdatedActiveRaceCarDataFromPhysics
// consumes the RACECAR-owned entries (legs L2..L6); THIS is the traffic module's consumer of
// the TRAFFIC_VEHICLE-owned ones, and it writes everything into the promoted car's
// TrafficPhysicsInfo, which RenderTrafficCar reads. Without it a traffic car's physics body
// dents (its sensors move) but the skinned mesh never receives the offsets -- "traffic doesn't
// really deform".
//
// CONSOLE SHAPE (one function, five legs, in this order):
//   A. StartMonitor(miPerfMon_ProcessDeformation)                            0x8271DEF0
//   B. for i in [0, miNumSkinnedModels):                                     0x8271DFF0..0x8271E970
//        B1. skin entry i owned by a traffic vehicle and that vehicle IsPhysical():
//            copy 128 offsets into maSkinningOffsets_Scratch, lane-wise max;   0x8271E240..0x8271E280
//            if IsAlive(): fatal test against the type's bbox               0x8271E284..0x8271E340
//        B2. base id i owned by a traffic vehicle, IsPhysical(), parts index >= 0:
//            four wheel transforms + mabWheelExists; exists && !attached => fatal
//                                                                           0x8271E430..0x8271E5FC
//        B3. locator entry i owned by a traffic vehicle and IsPhysical():
//            miNumLightLocators, the light-locator positions and tag types   0x8271E8E8..0x8271E958
//   C. zero every record's detached-part count                              0x8271E974..0x8271E990
//   D. detached-part render events -> the owning record's compact queue     0x8271E99C..0x8271EB20
//   E. glass smash/crack events -> mafGlassPaneFractureAmounts + flags       0x8271EB24..0x8271EC54
//   F. StopMonitor                                                           0x8271EC60
//
// THE TWO CONSTANTS. unk_8300CF80 / unk_8300CB10 are .bss vectors written by two dyn-init
// thunks in the XEX2 basefile (the same recovery the render TU's four constants went
// through): @0x82C663E8 and @0x82C66410 each `lfs f0, 0x4014(0x82000000)` -> `vspltw` ->
// `stvx128` to their .bss slot, and 0x82004014 reads 0x3DCCCCCD == 0.1f. The PS3 names them
// BrnTraffic::KF_MAX_DEFORMATION_FOR_FATAL_WIDTH_PERC / _LENGTH_PERC. Both are 0.1 -- a
// traffic car whose largest skin offset reaches a tenth of its full width (x) or length (z)
// is fatally crashing.
// ============================================================================

#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.h"

#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationOutputInterface.h" // DeformationOutputInterfaceForEntityModules, SkinData, VehicleLocatorOutput, the two queues
#include "GameSource/Physics/DeformationManager/SharedIO/BrnVehicleLocatorData.h"        // VehicleLocatorData
#include "GameShared/GameClasses/Physics/Deformation/BrnWheelPhysicalStates.h"           // WheelPhysicalStates
#include "GameSource/World/BrnEntityTypes.h"                                             // BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE
#include "GameShared/GameClasses/Graphics/CgsShaderConstants.h"                          // ShaderConstantTable
#include "GameShared/GameClasses/Core/CgsAssert.h"                                       // CGS_ASSERT
#include "rw/math/vpu/vector4_operation.h"                                               // rw::math::vpu::Max
#define CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/TrafficEntityModule/BrnTrafficEntityModule.cpp"


// The global runtime shader-constant register (X360 symbol mShaderConstantTable; bodied by the
// CgsShaderConstants TU). Same extern the traffic render TU carries.
namespace CgsGraphics { extern ::ShaderConstantTable mShaderConstantTable; }

namespace BrnTraffic
{

// ----------------------------------------------------------------------------------------
// BrnTraffic::SetGlassFractureConstants  @0x82714848 (53 instructions)  -- COMPLETE
//
// The traffic module's copy of BrnWorld::SetGlassFractureConstants @0x822BD280: identical
// store-for-store (constant 30 = {(1-s)*inv, inv, 0, 0} with inv = s > 0 ? 1/s : 0; constant
// 31 = the UV-offset vector verbatim, held in v127; constant 32 = {uv.x, uv.x*eq, uv.y,
// uv.y*eq}). The fdivs/fmuls/fsubs are single precision; IDA renders the two f32 arguments
// as doubles.
// ----------------------------------------------------------------------------------------
void SetGlassFractureConstants( f32 lfFractureStrength,
                                f32 lfEqualisationFactor,
                                const Vector2& lvUVScale,
                                Vector4 lvUVOffsets )
{
    // 0x82714870 `fcmpu cr6, f1, 0.0 ; ble` -> the 0.0 arm, else `fdivs f13, 1.0, f1`.
    const f32 lfInverseStrength =
        ( lfFractureStrength > 0.0f ) ? ( 1.0f / lfFractureStrength ) : 0.0f;

    const Vector4 lv4Fracture( ( 1.0f - lfFractureStrength ) * lfInverseStrength,
                                  lfInverseStrength,
                                  0.0f,
                                  0.0f );
    CgsGraphics::mShaderConstantTable.SetShaderConstantData( 30, lv4Fracture );

    CgsGraphics::mShaderConstantTable.SetShaderConstantData( 31, lvUVOffsets );

    const Vector4 lv4UVScale( lvUVScale.mV.x,
                                 lvUVScale.mV.x * lfEqualisationFactor,
                                 lvUVScale.mV.y,
                                 lvUVScale.mV.y * lfEqualisationFactor );
    CgsGraphics::mShaderConstantTable.SetShaderConstantData( 32, lv4UVScale );
}

// ----------------------------------------------------------------------------------------
// TrafficEntityModule::ProcessDeformationData  @0x8271DEB0 (883 instructions)  -- COMPLETE
// ----------------------------------------------------------------------------------------
void TrafficEntityModule::ProcessDeformationData(
    const BrnPhysics::Deformation::DeformationOutputInterfaceForEntityModules* lpDefInterface )
{
    CgsDev::PerfMonCpu::StartMonitor( miPerfMon_ProcessDeformation );

    // One index walks the interface's three parallel tables: skin records, wheel states and locator records.
    s32 liNumModels = lpDefInterface->GetNumSkinnedModels();
    for ( s32 liIndex = 0; liIndex < liNumModels; ++liIndex )
    {
        const BrnPhysics::Deformation::SkinData* lpSkinData = &lpDefInterface->GetSkinData( liIndex );

        if ( lpSkinData->mEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )
        {
            u32      luTrafficIndex = lpSkinData->mEntityId.GetEntityIndex();
            Vehicle* lpVehicle      = GetVehicle( luTrafficIndex );
            CGS_ASSERT_AT( lpVehicle != 0, "lpVehicle", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3145 );

            if ( lpVehicle->IsPhysical() )
            {
                s8 liPhysicalIndex = lpVehicle->GetPhysicalPartsIndex();
                CGS_ASSERT_STREAM_AT( liPhysicalIndex >= 0,
                                      "Traffic vehicle " << luTrafficIndex << " is physical but has no parts data", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3149 );
                CGS_ASSERT_AT( maTrafficPhysicsInfoListBits.IsBitSet( liPhysicalIndex ),
                               "maTrafficPhysicsInfoListBits.IsBitSet( liPhysicalIndex )", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3150 );

                TrafficPhysicsInfo* lpPhysInfo = &maTrafficPhysicsInfoList[ liPhysicalIndex ];
                CGS_ASSERT_AT( lpPhysInfo != 0, "lpPhysInfo", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3153 );

                Vector3 lMaxOffset = rw::math::vpu::GetVector3_Zero();
                for ( s32 liVecLoop = 0; liVecLoop < 128; ++liVecLoop )
                {
                    lpPhysInfo->maSkinningOffsets_Scratch[ liVecLoop ] =
                        static_cast<const Vector3Plus*>( lpSkinData->mpSkinOffsets_Scratch )[ liVecLoop ];
                    lMaxOffset = rw::math::vpu::Max( lMaxOffset, lpPhysInfo->maSkinningOffsets_Scratch[ liVecLoop ].GetVector3() );
                }

                if ( lpVehicle->IsAlive() )
                {
                    const VehicleTypeRuntime* lpVehicleRuntime = GetVehicleTypeRuntime( lpVehicle->GetVehicleType() );
                    CGS_ASSERT_AT( lpVehicleRuntime != 0, "lpVehicleRuntime", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3169 );

                    Vector3  lVehicleBBox            = lpVehicleRuntime->GetBBoxHalfSize() * rw::math::vpu::GetVecFloat_Two();
                    VecFloat lVehicleMaxWidthOffset  = lVehicleBBox.GetX() * KF_MAX_DEFORMATION_FOR_FATAL_WIDTH_PERC;
                    VecFloat lVehicleMaxLengthOffset = lVehicleBBox.GetZ() * KF_MAX_DEFORMATION_FOR_FATAL_LENGTH_PERC;

                    if ( lMaxOffset.GetX() >= lVehicleMaxWidthOffset || lMaxOffset.GetZ() >= lVehicleMaxLengthOffset )
                    {
                        lpPhysInfo->mbIsFatallyCrashing = true;
                    }
                }
            }
        }

        // The owner test is on the wheel states' base id, the index on the skin record's id (0x8271E344..0x8271E35C).
        if ( ( static_cast<u32>( lpDefInterface->GetBaseId( liIndex ) >> 32 ) >> 24 ) == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )
        {
            u32 luTrafficIndex = lpSkinData->mEntityId.GetEntityIndex();
            if ( GetVehicle( luTrafficIndex )->IsPhysical() )
            {
                s8 liPhysicalIndex = GetVehicle( luTrafficIndex )->GetPhysicalPartsIndex();
                if ( liPhysicalIndex >= 0 )
                {
                    TrafficPhysicsInfo* lpPhysInfo = &maTrafficPhysicsInfoList[ liPhysicalIndex ];
                    CGS_ASSERT_AT( lpPhysInfo != 0, "lpPhysInfo", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3195 );

                    const BrnPhysics::Deformation::WheelPhysicalStates* lpWheelStates =
                        static_cast<const BrnPhysics::Deformation::WheelPhysicalStates*>( lpDefInterface->GetWheelStateSlot( liIndex ) );

                    for ( s32 liWheelIndex = 0; liWheelIndex < 4; ++liWheelIndex )
                    {
                        CGS_ASSERT_AT( maTrafficPhysicsInfoListBits.IsBitSet( liPhysicalIndex ),
                                       "maTrafficPhysicsInfoListBits.IsBitSet(liPhysicalIndex)", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3199 );

                        lpPhysInfo->maWheelTransforms[ liWheelIndex ] = lpWheelStates->maStates[ liWheelIndex ].mWorldSpaceTransform;
                        lpPhysInfo->mabWheelExists[ liWheelIndex ]    = lpWheelStates->mabWheelExists[ liWheelIndex ];

                        if ( lpWheelStates->mabWheelExists[ liWheelIndex ] && !lpWheelStates->mabWheelAttached[ liWheelIndex ] )
                        {
                            lpPhysInfo->mbIsFatallyCrashing = true;
                        }
                    }
                }
            }
        }

        const BrnPhysics::Deformation::VehicleLocatorOutput* lpLocatorOutput = &lpDefInterface->GetLocatorOutput( liIndex );
        const BrnPhysics::Deformation::VehicleLocatorData*   lpLocatorData   = lpLocatorOutput->mpLocatorData;

        if ( lpLocatorOutput->mEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )
        {
            u32 luTrafficIndex = lpLocatorOutput->mEntityId.GetEntityIndex();
            if ( GetVehicle( luTrafficIndex )->IsPhysical() )
            {
                s8 liPhysicalIndex = GetVehicle( luTrafficIndex )->GetPhysicalPartsIndex();
                CGS_ASSERT_STREAM_AT( liPhysicalIndex >= 0,
                                      "Traffic vehicle " << luTrafficIndex << " is physical but has no parts data", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3224 );
                CGS_ASSERT_AT( maTrafficPhysicsInfoListBits.IsBitSet( liPhysicalIndex ),
                               "maTrafficPhysicsInfoListBits.IsBitSet( liPhysicalIndex )", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3225 );

                maTrafficPhysicsInfoList[ liPhysicalIndex ].miNumLightLocators = static_cast<s8>( lpLocatorData->miNumLightLocators );
                for ( s32 liLightLoop = 0; liLightLoop < lpLocatorData->miNumLightLocators; ++liLightLoop )
                {
                    maTrafficPhysicsInfoList[ liPhysicalIndex ].maLightLocatorPositions[ liLightLoop ] =
                        lpLocatorData->maLightLocators[ liLightLoop ].Pos();
                    maTrafficPhysicsInfoList[ liPhysicalIndex ].maLightTagPointTypes[ liLightLoop ] =
                        static_cast<u8>( lpLocatorData->maLightLocatorTypes[ liLightLoop ] );   // stbx at 0x8271E948
                }
            }
        }
    }

    for ( u32 luPhysLoop = 0; luPhysLoop < 25; ++luPhysLoop )
    {
        maTrafficPhysicsInfoList[ luPhysLoop ].mDetachedPartQueue.muNumParts = 0;
    }

    s32 liNumParts = lpDefInterface->GetDetachedPartRenderQueue().GetLength();
    BrnPhysics::Deformation::DetachedPartRenderEvent lEvent;
    for ( s32 liPartLoop = 0; liPartLoop < liNumParts; ++liPartLoop )
    {
        lEvent = lpDefInterface->GetDetachedPartRenderQueue().GetEvent( liPartLoop );

        if ( lEvent.mVehicleEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )
        {
            u32      luIndex   = lEvent.mVehicleEntityId.GetEntityIndex();
            Vehicle* lpVehicle = GetVehicle( luIndex );
            if ( lpVehicle->IsPhysical() )
            {
                s32 liPhysicalIndex = lpVehicle->GetPhysicalPartsIndex();
                u32 luSlot          = maTrafficPhysicsInfoList[ liPhysicalIndex ].mDetachedPartQueue.muNumParts;
                CGS_ASSERT_AT( luSlot < BrnPhysics::Deformation::KU_MAX_DETACHED_PARTS_PER_VEHICLE,
                               "luSlot < BrnPhysics::Deformation::KU_MAX_DETACHED_PARTS_PER_VEHICLE", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3258 );
                CGS_ASSERT_AT( lEvent.miPartIndex <= 0xff, "lEvent.miPartIndex <= 0xff", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3259 );

                maTrafficPhysicsInfoList[ liPhysicalIndex ].mDetachedPartQueue.mau8PartIndex[ luSlot ] = static_cast<u8>( lEvent.miPartIndex );
                maTrafficPhysicsInfoList[ liPhysicalIndex ].mDetachedPartQueue.maTransforms[ luSlot ]  = lEvent.mTransform;
                ++maTrafficPhysicsInfoList[ liPhysicalIndex ].mDetachedPartQueue.muNumParts;
            }
        }
    }

    s32 liNumGlassEvents = lpDefInterface->GetGlassSmashOrCrackQueue().GetLength();
    BrnPhysics::Deformation::GlassSmashOrCrackEvent lGlassEvent;
    for ( s32 liGlassLoop = 0; liGlassLoop < liNumGlassEvents; ++liGlassLoop )
    {
        lGlassEvent = lpDefInterface->GetGlassSmashOrCrackQueue().GetEvent( liGlassLoop );

        if ( lGlassEvent.mVehicleEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )
        {
            u32      luIndex   = lGlassEvent.mVehicleEntityId.GetEntityIndex();
            Vehicle* lpVehicle = GetVehicle( luIndex );
            if ( lpVehicle->IsPhysical() )
            {
                // The glass panes are the body parts 16..23.
                u32 luOffset = lGlassEvent.meGlassPart - 16;
                CGS_ASSERT_AT( luOffset < 8, "luOffset < 8", CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP, 3293 );

                TrafficPhysicsInfo* lpPhysicsInfo = GetTrafficPhysicsInfoForVehicl( luIndex );
                if ( lGlassEvent.meNewState == BrnPhysics::Deformation::E_GLASS_STATE_CRACKED )
                {
                    f32 lfPreviousCrackAmount = lpPhysicsInfo->mafGlassPaneFractureAmounts[ luOffset ];
                    f32 lfNewCrackAmount      = lGlassEvent.mfCrackAmount;
                    lpPhysicsInfo->mafGlassPaneFractureAmounts[ luOffset ] =
                        rw::math::fpu::Min( rw::math::fpu::Max( lfNewCrackAmount, lfPreviousCrackAmount ), 1.0f );

                    u8 lu8GlassPaneOffset = static_cast<u8>( 1 << luOffset );
                    lpPhysicsInfo->mu8RenderDamageFlags |= lu8GlassPaneOffset;
                }
                else if ( lGlassEvent.meNewState == BrnPhysics::Deformation::E_GLASS_STATE_SMASHED )
                {
                    u8 lu8GlassPaneOffset = static_cast<u8>( 1 << luOffset );
                    lpPhysicsInfo->mu8RenderDamageFlags |= lu8GlassPaneOffset;
                    lpPhysicsInfo->mafGlassPaneFractureAmounts[ luOffset ] = 2.0f;   // 0x820BA86C
                }
            }
        }
    }

    CgsDev::PerfMonCpu::StopMonitor( miPerfMon_ProcessDeformation );
}

} // namespace BrnTraffic

#undef CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULE_CPP

