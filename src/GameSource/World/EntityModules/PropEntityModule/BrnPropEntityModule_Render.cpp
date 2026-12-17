// ============================================================================
// b5-decomp/src/GameSource/World/EntityModules/PropEntityModule/
//   BrnPropEntityModule_Render.cpp
//
// The prop-entity RENDER leg, reconstructed from BURNOUT_X360_ARTIST.XEX:
//   BrnWorld::PropEntityModule::GenerateDispatchLists  @ 0x822FB4F0  (774 insns)
//   BrnWorld::PropEntityModule::RenderPropAndCoronas   @ 0x822DC010  (187 insns)
//   BrnWorld::PropEntityModule::RenderModel            @ 0x822C4918  (620 insns)
//
// This is the consumer of WorldModule::FilterFrustumTestResults' maPropEntityIds
// (owner 3 = a whole prop, owner 34 = a replay prop/part). Everything downstream
// already works: props submit to GDL OBJECT list 11, BrnRendererModule::
// ConvertObjectsToMeshes expands that into mesh lists 11/15 and RenderWorldPasses
// dispatches them.
//
// ---- THE CALLING CONVENTION, PINNED FROM THE ASM ---------------------------
// All three signatures were re-derived from the X360 parameter-save area rather
// than trusted from Hex-Rays (which renders GenerateDispatchLists as 37 ints and
// RenderPropAndCoronas as 21). The rule that makes the three consistent, read off
// the homing stores in GenerateDispatchLists' prologue (r4->arg_1C, r5->arg_24,
// r6->arg_2C, r8->arg_4C, r9->arg_54, r10->arg_5C) plus the caller/callee stack
// offsets that must agree (WorldModule::GenerateDispatchLists @0x827D295C writes
// arg_64 / arg_6F / arg_77; RenderModel reads arg_6C / arg_77 / arg_7F / arg_84):
//
//   * the parameter save area starts at incoming-SP + 0x14 and advances 8 bytes
//     per parameter;
//   * a __vector4 parameter is passed in v1 and reserves 16 bytes of save area but
//     consumes NO GPR;
//   * a float parameter is passed in f1 and DOES consume its GPR slot (the
//     PPC float-arg rule this project keeps getting bitten by);
//   * GPR assignment counts non-vector parameters only: r3..r10, then the stack.
//
// Applying it:
//   GenerateDispatchLists  this r3 | lpInput r4 | array r5 | viewProj r6 |
//                          cameraPos v1 | zoom f1 (skips r7) | shaderLod r8 |
//                          modelOnly r9 | opaque r10 | transparent @0x64 |
//                          lbRenderingEnvironmentMap @0x6C | lbRenderCoronas @0x74
//   RenderModel            this r3 | model r4 | transform r5 | frame r6 |
//                          viewProj r7 | cameraPos v1 | zoom f1 (skips r8) |
//                          modelOnly r9 | opaque r10 | transparent @0x6C |
//                          envMap @0x74 | zOnly @0x7C | shaderLod @0x84
//   RenderPropAndCoronas   this r3 | propGraphics r4 | transform r5 | typeId r6 |
//                          frame r7 | viewProj r8 | cameraPos v1 | zoom f1 (skips
//                          r9) | modelOnly r10 | opaque @0x64 | transparent @0x6C |
//                          envMap @0x74 | shaderLod @0x7C | renderCoronas @0x84 |
//                          VFXProp table @0x8C | zOnly @0x94 | coronas @0x9C
//
// The two TRAILING BOOLS on GenerateDispatchLists are REAL (the DecFIGS DWARF
// declares them too: BrnEntityModuleUnity.cpp:33003 names them
// lbRenderingEnvironmentMap / lbRenderCoronas). Proof from the two call sites in
// WorldModule::GenerateDispatchLists @0x827D1CE8:
//   main-view  @0x827D294C..0x827D2958 : @0x6F = r31(0), @0x77 = 1,  @0x64 = 15
//   env-map    @0x827D2C58..0x827D2C70 : @0x6F = 1,      @0x77 = r31(0), @0x64 = r28
// i.e. the main view renders coronas and is not the env map; the env-map face pass
// is the env map and renders no coronas. Dropping them collapsed the two passes.
//
// ---- WHAT IS PARKED (named, none of it faked) ------------------------------
// 1. THE REPLAY ARMS of GenerateDispatchLists (owner 34, and the three mbInReplay
//    gates on the live arm). They need BrnWorld::PropEntityModule::RenderReplayProp
//    (a separate X360 function, 14 parameters, not declared in the module header and
//    not in this slice), BrnReplays::PropSerialiserFrame::IsCellActive /
//    IsPropAddedToScene / GetPartTransform, and PropZoneManager's private
//    mauStartIndexOfZone[] to turn a global entity index into a zone-local one. A
//    one-shot log fires the first time a replay id reaches this function.
// 2. THE CORONA LOOP of RenderPropAndCoronas (the whole tail after the RenderModel
//    call). Fully decoded -- see the block comment at the call site -- but it walks
//    BrnParticle::VFXPropCollection / VFXProp / VFXPropState / VFXCoronaType /
//    VFXCoronaTypeData, and of those only VFXPropCollection even has a forward
//    declaration in the tree (SharedClasses/Graphics/VFXPropsResourceType.h holds
//    only the resource-type handler). Those are STREAMED SERIALISED records; minting
//    their host layouts from the DWARF outside this slice is exactly how a silent
//    on-disc/host stride mismatch gets in. Left for the TU that homes them.
// The original bounding-circle tail and its image-backed debug constants are recovered below.
//
// ---- Model::RenderModelOnly ------------------------------------------------
// RenderModel is one of the five sites the X360 inlines Model::RenderModelOnly into
// (the asserts carry CgsModel.h lines 399/400/403/404/409/410/412; the DWARF declares
// it at CgsModel.h:158 with 16 parameters). There is no out-of-line symbol anywhere in
// the image. Following A5's precedent in CgsModel.cpp's FlushInstanceCollection, the
// expansion is reproduced VERBATIM at its site rather than synthesised into a general
// member. A joint de-inlining pass now looks WORTHWHILE and cheap: this file's two
// expansions (the Z-only arm and the camera arm) plus WorldEntityModule::RenderInstance
// already agree on the same twelve-step shape -- GetRenderable / assert / GetList /
// GetBin / SetShaderConstantData(0, transform) / (count % 128 == 0) / BeginPacket /
// AddToBin / EndPacket / Submit -- and differ only in the technique byte, the two list
// ids and the trailer. Four of the five sites are now written; the fifth
// (TrafficEntityModule::RenderTrafficCar @0x82728B08) is the only one still unread.
// ============================================================================

#include "GameSource/World/EntityModules/PropEntityModule/BrnPropEntityModule.h"
#include "GameSource/World/EntityModules/PropEntityModule/BrnPropEntityModuleIO.h"

#include "GameSource/World/BrnEntityTypes.h"                              // E_ENTITYTYPE_PROP
#include "GameSource/World/BrnShaderLodInfo.h"                            // ShaderLodInfo
#include "GameSource/Effects/Props/PropCollisions.h"                      // BrnParticle::VFXProp / VFXPropState / VFXCoronaType / VFXCoronaTypeData
#include "GameSource/Graphics/BrnCoronaManager.h"                         // BrnCoronaManager::BrnSubmissionInterface::AddPropCorona
#include "GameSource/World/ShadowMap/BrnShadowMap.h"                      // BrnWorld::ShadowMap

#include "SharedClasses/Physics/Props/BrnPropGraphicsList.h"              // PropGraphics / PropPartGraphics
#include "SharedClasses/Physics/Props/BrnPropPhysicsDataHeader.h"         // PropPhysicsDataHeader::GetType
#include "SharedClasses/Physics/Props/BrnPhysicsPropTypeData.h"           // PropTypeData::GetNumberOfParts

#include "GameShared/GameClasses/Graphics/CgsModel.h"                     // Model / Renderable
#include "GameShared/GameClasses/Graphics/CgsShaderConstants.h"           // ShaderConstantTable
#include "GameShared/GameClasses/Graphics/Dispatch/CgsDispatcher.h"       // DispatchFrame / Bin / List
#include "GameShared/GameClasses/Graphics/Dispatch/CgsDispatcherCommands.h" // DrawRenderable::AddToBin
#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                // CgsDev::Log::gpDebugPrint
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"
#include "rw/math/vpu/vector3_operation.h"                                // MagnitudeSquared

#include <cstddef>   // offsetof (the layout tripwire below)
#include <stdlib.h>  // getenv   ([DIAG] BRN_PROP_DIAG, wave Q6)

// The global runtime shader-constant register (X360 symbol mShaderConstantTable; bodied by
// the CgsShaderConstants TU). Mirrors the committed extern in the sibling render TUs.
namespace CgsGraphics { extern ::ShaderConstantTable mShaderConstantTable; }

// The X360 tests the visible id's owner against 3 AND 34. BrnEntityTypes.h's enum names
// E_ENTITYTYPE_FIRST_REPLAY_TYPE(32) and E_ENTITYTYPE_REPLAY_RACECAR(33) and then stops at
// E_ENTITYTYPE_COUNT(34), so 34 -- the REPLAY PROP owner -- is unnamed there.
// PropEntityModule::LeaveReplay @0x822C4810 pins it: it removes scene entities
// `(i << 10) | 0x22000000` (replay props) and `(i << 10) | 0x22000001` (replay parts).
// Named locally rather than editing the shared enum from this slice.
static const u8 KU8_ENTITYTYPE_REPLAY_PROP = 34;

#ifndef CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE
#define CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/PropEntityModule/BrnPropEntityModule.cpp"
#endif
#define CGS_ARTIST_FILE_CGSMODEL_H "..\\..\\..\\GameShared\\GameClasses\\Graphics/CgsModel.h"

namespace BrnWorld
{
// ARTIST image: byte_82CDB6B0 = 1, flt_82CDB6B4 = 2000.0f. Both have only their
// RenderModel reader in the absolute-address scan; neither has a CRT-init writer.
static bool sbDrawPropCircles = true;
static f32 sfPropCircleDrawDistance = 2000.0f;

// DWARF BrnPropEntityModule.cpp:50..:54, file scope. The three vectors are .bss, filled by dynamic
// initialisers in declaration order (0x82C4C1A0: vspltw of the float at 0x82014698 = 10000.0 into
// 0x82FAD730; 0x82C4C1C8: (0, 3, 0) from 0x82001CC0 / 0x82004270 into 0x82FAD740; 0x82C4C208:
// (0, 5, 0) from 0x82001CC0 / 0x820149B4 into 0x82FAD900). The rescore at 0x822FC098..0x822FC0A4
// adds 0x82FAD900 for a billboard and 0x82FAD740 otherwise. The frequency is `li r11, 0x3C` at 0x822FC0C4.
const int32_t KI_UPDATE_VISIBLE_SIGNS_FREQUENCY = 60;                                                      // :50
const rw::math::vpu::VecFloat KVF_VISIBLE_SIGN_INFO_RADIUS_SQUARED( 10000.0f );                           // :52 0x82014698 (.bss 0x82FAD730)
const rw::math::vpu::Vector3 KVF_DISPLACEMENT_FOR_OVERHEAD_SIGN_SCORES( 0.0f, 3.0f, 0.0f );                // :53 0x82004270 (.bss 0x82FAD740)
const rw::math::vpu::Vector3 KVF_DISPLACEMENT_FOR_BILLBOARD_SCORES( 0.0f, 5.0f, 0.0f );                    // :54 0x820149B4 (.bss 0x82FAD900)

// =============================================================================
// Layout tripwires for the ONE structural assumption this TU makes (never called).
// It is a file-scope static, not a PropEntityModule member: the class already has an
// _AssertLayout() declared and defined in B1's BrnPropEntityModule.cpp, and a second
// definition would be an ODR violation.
//
// The assumption: the X360 hands RenderPropAndCoronas / RenderModel the raw
// PropEntityInstance* / PropPartEntityInstance* where a `const Matrix44Affine*` is
// expected (@0x822FB9B8 `mr r5,r29` and @0x822FBAE4 `lvx128 v0,r0,r31`). That is only
// legal because the world transform is the FIRST member of both. This TU spells the
// argument &instance->mWorldTransform, so the two stay equivalent -- these asserts are
// what would fail loudly if a future layout change broke that equivalence and someone
// reintroduced the pointer-punning form.
// =============================================================================
static void _AssertRenderLayout()
{
    CGS_STATIC_ASSERT(( offsetof( PropEntityInstance, mWorldTransform ) == 0),
                   "PropEntityInstance::mWorldTransform must be the first member" );
    CGS_STATIC_ASSERT(( offsetof( PropPartEntityInstance, mWorldTransform ) == 0),
                   "PropPartEntityInstance::mWorldTransform must be the first member" );
}

// =============================================================================
// RenderModel  @ 0x822C4918  (BrnPropEntityModule.cpp:2425 in the DWARF)
//
// Distance-cull, pick the LOD state, then either buffer the model for instanced
// collection or expand Model::RenderModelOnly inline and stamp one DrawRenderable.
// Returns false when the model was culled (RenderPropAndCoronas uses the return to
// decide whether the prop's coronas are submitted at all), true otherwise.
//
// PARAMETER NAMES are the DecFIGS DWARF's (BrnEntityModuleUnity.cpp:18704). The
// committed header spells the two bools lbIsPart / lbIsSmashed -- they are NOT that:
// the asm uses the first to select the env-map technique / LOD state 2 and the second
// to take the Z-only draw path. Reported to the conductor for a rename; the positions
// and types are identical, so this definition matches the declaration either way.
// =============================================================================
bool
PropEntityModule::RenderModel(
    CgsGraphics::Model*     lpModel,
    const Matrix44Affine*   lpTransform,
    DispatchFrame*          lpDispatchFrame,
    Matrix44::InParam       lCameraViewProjection,
    Vector3::InParam        lCameraPosition,
    f32                     lfLodDistanceZoomScale,
    s32                     liModelOnlyDisplayList,
    s32                     liOpaqueList,
    s32                     liTransparentList,
    bool                    lbRenderingEnvironmentMap,
    bool                    lbUseZOnlyRendering,
    const ShaderLodInfo*    lpShaderLodInfo )
{
    // @0x822C4938: the incoming r7 (lCameraViewProjection) is homed nowhere and read
    // nowhere -- the shipped body never uses it. Kept in the signature because both the
    // DWARF and every call site pass it.
    (void)lCameraViewProjection;

    CGS_ASSERT_AT( lpModel != 0, "lpModel != NULL" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 3008);
    CGS_ASSERT_AT( lpModel->GetNumLods() > 0, "lpModel->GetNumLods() > 0" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 3009);

    // @0x822C49A4..0x822C49D8. The cull metric is the SCALED squared distance from the
    // camera to the transform's translation row.
    const f32 lfScaledDistanceSq =
        rw::math::vpu::MagnitudeSquared( lCameraPosition - lpTransform->Pos() )
        * lfLodDistanceZoomScale;

    const u32 luNumLods    = lpModel->GetNumLods();
    const u32 luLastLod    = luNumLods - 1;
    CGS_ASSERT_AT( luLastLod < luNumLods, "Invalid LOD index" , CGS_ARTIST_FILE_CGSMODEL_H, 367);

    // @0x822C4A00..0x822C4A4C: cull against the LAST lod's switch distance (overridden by
    // the debug slider when mbOverrideLodDistances is armed). `addis r11,r31,3 ; addi
    // r11,r11,0x4CD3 ; slwi 2` is (numLods + 0x34CD3) * 4 == module + 0xD3350 +
    // (numLods-1)*4 == &mauOverrideLodDistances[numLods-1] -- indexed by NAME here.
    f32 lfCullDistance = lpModel->GetLodDistance( luLastLod );
    if ( mbOverrideLodDistances )
    {
        lfCullDistance = static_cast< f32 >( mauOverrideLodDistances[ luLastLod ] );
    }
    if ( !(lfScaledDistanceSq < lfCullDistance * lfCullDistance) )
        return false;

    // ARTIST 0x822C4A68: debug override first, then fixed LOD 2 for env maps.
    CgsGraphics::Model::State leLodState = CgsGraphics::Model::E_STATE_LOD_0;
    if ( mbOverrideLod )
    {
        const CgsGraphics::Model::State leOverride =
            static_cast< CgsGraphics::Model::State >( miLodOverrideValue );
        if ( !lpModel->DoesStateExist( leOverride ) )
        {
            return false;
        }
        leLodState = leOverride;
    }
    else if ( lbRenderingEnvironmentMap )
    {
        const CgsGraphics::Model::State leReflectionLod = CgsGraphics::Model::E_STATE_LOD_2;
        if ( !lpModel->DoesStateExist( leReflectionLod ) )
        {
            return false;
        }
        leLodState = leReflectionLod;
    }
    else
    {
        // First existing LOD whose (possibly overridden) switch distance covers us.
        // The X360 leaves leLodState at 0 when the walk falls off the end.
        for ( u32 luLod = 0; luLod < luNumLods; ++luLod )
        {
            const CgsGraphics::Model::State leCandidate =
                static_cast< CgsGraphics::Model::State >( luLod );
            if ( !lpModel->DoesStateExist( leCandidate ) )
            {
                continue;
            }

            f32 lfLodDistance = lpModel->GetLodDistance( luLod );
            if ( mbOverrideLodDistances )
            {
                lfLodDistance = static_cast< f32 >( mauOverrideLodDistances[ luLod ] );
            }

            if ( lfScaledDistanceSq <= lfLodDistance * lfLodDistance )
            {
                leLodState = leCandidate;
                break;
            }
        }
    }

    CGS_ASSERT_AT( lpModel->DoesStateExist( leLodState ), "lpModel->DoesStateExist( leLodState )" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 3092);
    // ---- instanced models go to the collector, not to a draw ----------------
    // @0x822C4B90: bit 0 of mu8Flags. The collector batches up to
    // Model::KU_MAX_INSTANCES_PER_GROUP compatible submissions into ONE DrawRenderable.
    if ( lpModel->GetFlag( CgsGraphics::Model::E_FLAG_MODEL_USES_INSTANCE_SHADER ) )
    {
        CgsGraphics::ModelInstanceCollector::AddInstance( lpModel, lpTransform, leLodState );
        return true;
    }

    // ---- technique byte (@0x822C4DC0..0x822C4EB0) ---------------------------
    // The Z-only arm hard-codes E_TECHNIQUE_ZONLY; otherwise this is exactly
    // ShaderLodInfo's two queries, whose bodies the X360 folded in here (the override /
    // mbUseShaderLod / clamped-bounding-sphere chain at 0x822C4E0C..0x822C4EAC reads
    // lpShaderLodInfo +0x24 / +0x28 / +0x2C / +0x10 / +0x00, i.e. miEnvMapTechnique /
    // miOverrideTechnique / mbUseShaderLod / mMaxBelievableRadius / mShaderLod1NearDistance).
    u8 lu8Technique;
    if ( lbUseZOnlyRendering )
    {
        lu8Technique = static_cast< u8 >( E_TECHNIQUE_ZONLY );
    }
    else if ( lbRenderingEnvironmentMap )
    {
        lu8Technique = static_cast< u8 >( lpShaderLodInfo->GetEnvMapTechnique() );
    }
    else
    {
        const Renderable* lpLod0Renderable =
            lpModel->GetRenderable( CgsGraphics::Model::E_STATE_LOD_0 );
        lu8Technique = static_cast< u8 >( lpShaderLodInfo->GetLodTechnique(
            lpLod0Renderable->mBoundingSphere, *lpTransform, lCameraPosition ) );
    }

    // =========================================================================
    // Model::RenderModelOnly INLINED (CgsModel.h:399/400/403/404/409/410/412).
    // Reproduced at the site; see the banner.
    // =========================================================================
    CGS_ASSERT( leLodState < CgsGraphics::Model::E_STATE_COUNT, "leState < E_STATE_COUNT" );

    const Renderable* lpRenderable = lpModel->GetRenderable( leLodState );
    CGS_ASSERT( lpRenderable != 0, "Missing renderable in a model" );
    CGS_ASSERT( lpDispatchFrame != 0, "lpDispatchFrame" );

    CgsGraphics::DispatchList* lpDispatchList =
        lpDispatchFrame->GetList( static_cast< u32 >( liModelOnlyDisplayList ) );
    CgsGraphics::DispatchBin*  lpDispatchBin  = &lpDispatchFrame->GetBin();
    CGS_ASSERT( lpDispatchBin != 0, "lpDispatchBin" );
    CGS_ASSERT( lpDispatchList != 0, "lpDispatchList" );
    CGS_ASSERT( !lpModel->GetFlag( CgsGraphics::Model::E_FLAG_MODEL_USES_INSTANCE_SHADER ),
                "lbInstancing == GetFlag(CgsGraphics::Model::E_FLAG_MODEL_USES_INSTANCE_SHADER)" );

    CgsGraphics::mShaderConstantTable.SetShaderConstantData( 0, *lpTransform );

    // @0x822C4D80 / @0x822C506C: `clrlwi r11,r30,25 ; cntlzw ; extrwi r5,r11,1,26` is the
    // strength-reduced (count % Model::KU_OBJECTS_PER_JOB_BLOCK) == 0 resend cadence, read
    // BEFORE BeginPacket.
    const bool lbSendAllShaderConstants =
        ( lpDispatchList->GetCount() % CgsGraphics::Model::KU_OBJECTS_PER_JOB_BLOCK ) == 0u;

    lpDispatchBin->BeginPacket();
    if ( lbUseZOnlyRendering )
    {
        // @0x822C4D7C..0x822C4DB8. BOTH mesh-list slots take the OPAQUE list (`extsb r7,r16 ;
        // mr r6,r7`), the frustum-enable byte and the technique byte are both 1, the draw is
        // Z-only, and the trailer is preZList 0xFF / preZTechnique 0 / instanceCount 0 /
        // excludeMeshBits 0. Same shape as WorldEntityModule::RenderInstance's shadow arm.
        CgsGraphics::DrawRenderable::AddToBin(
            lpRenderable, lpDispatchFrame, lbSendAllShaderConstants,
            static_cast< s8 >( liOpaqueList ), static_cast< s8 >( liOpaqueList ),
            1u, lu8Technique, true,
            0xFFu, 0u, 0, 0u );
    }
    else
    {
        // @0x822C5068..0x822C50A8. r6 = extsb(liOpaqueList), r7 = extsb(arg_6C) =
        // liTransparentList, r8 = 1 (frustum enable), r9 = the technique byte, r10 = 0
        // (not Z-only); trailer preZList 0xFF / preZTechnique 0 / instanceCount 0 /
        // excludeMeshBits 0. Note the prop path sends 0xFF -- "no pre-Z re-emit" -- always,
        // unlike the world path, which forwards the caller's pre-Z list id.
        CgsGraphics::DrawRenderable::AddToBin(
            lpRenderable, lpDispatchFrame, lbSendAllShaderConstants,
            static_cast< s8 >( liOpaqueList ), static_cast< s8 >( liTransparentList ),
            1u, lu8Technique, false,
            0xFFu, 0u, 0, 0u );
    }

    // @0x822C50AC..0x822C50C0: DispatchBin::EndPacket() inlined, submitted with sort key 0.
    lpDispatchList->Submit( 0, lpDispatchBin->EndPacket() );

    // ARTIST 0x822C50C4..0x822C52AC. The live menu gate owns the original
    // distance-limited, LOD-coloured prop bounding-circle tail.

    return true;
}

// =============================================================================
// RenderPropAndCoronas  @ 0x822DC010  (187 insns)
//
// ⚠️ SIGNATURE CORRECTED. B1 placed a placeholder modelled on RenderModel because the
// DecFIGS DWARF does not declare this X360-only function and Hex-Rays renders it as a
// 21-int blob. The real shape, pinned off the prologue @0x822DC030..0x822DC074 and the
// single call site @0x822FB9A8..0x822FBA04 (offsets per the banner's ABI rule):
//
//   r3  this
//   r4  const BrnPhysics::Props::PropGraphics*  -- NOT a Model*. The body's very first
//       act is `lwz r4,4(r4)`, i.e. lpPropGraphics->mpPropModel (console +4), which it
//       forwards as RenderModel's lpModel. GDL passes the table slot straight from
//       mPropGraphicsManager.
//   r5  const Matrix44Affine* -- forwarded UNCHANGED as RenderModel's lpTransform and
//       then re-read at +0x00/+0x10/+0x20/+0x30 for the corona transform. GDL passes the
//       PropEntityInstance*, whose mWorldTransform is at offset 0.
//   r6  u32 luPropTypeId -- bounds-checked against the VFX prop table and used as its
//       16-byte-strided index.
//   r7  DispatchFrame*        r8  const Matrix44&        v1  Vector3 camera position
//   f1  f32 zoom scale (skips r9)                        r10 s32 liModelOnlyDisplayList
//   @0x64 liOpaqueList   @0x6C liTransparentList   @0x74 bool lbRenderingEnvironmentMap
//   @0x7C const ShaderLodInfo*                     @0x84 bool lbRenderCoronas
//   @0x8C BrnParticle::VFXProp* (the collection's prop table, which GDL pre-loads once)
//   @0x94 bool lbUseZOnlyRendering
//   @0x9C BrnCoronaManager::BrnSubmissionInterface*  -- taken here as the console's raw
//         32-bit word, because that is what InputBuffer_Dispatch still stores it as (see
//         that header's POINTER WIDTH note); the parked corona loop never dereferences it,
//         and reconstituting a host pointer from a 32-bit slot would be the truncation bug.
//
// RETURN TYPE: void. The epilogue sets no r3 (both early-outs branch straight to it with
// whatever RenderModel left there), and the only caller discards it. B1's `bool` was
// copied from RenderModel.
//
// Because the corona half is parked (banner item 2) the last three parameters would be
// unused; they are kept in the signature -- they are what the console passes, and the
// follow-up TU needs them. The two the parked loop no longer needs a TYPE for
// (the VFX prop table and the corona interface) are taken as the console's raw words so
// this file does not have to mint a serialised-record layout it cannot verify.
// =============================================================================
void
PropEntityModule::RenderPropAndCoronas(
    const BrnPhysics::Props::PropGraphics* lpPropGraphics,
    const Matrix44Affine*   lpTransform,
    u32                     luPropTypeId,
    DispatchFrame*          lpDispatchFrame,
    Matrix44::InParam       lCameraViewProjection,
    Vector3::InParam        lCameraPosition,
    f32                     lfLodDistanceZoomScale,
    s32                     liModelOnlyDisplayList,
    s32                     liOpaqueList,
    s32                     liTransparentList,
    bool                    lbRenderingEnvironmentMap,
    const ShaderLodInfo*    lpShaderLodInfo,
    bool                    lbRenderCoronas,
    const BrnParticle::VFXProp* lpaProps,
    bool                    lbUseZOnlyRendering,
    BrnCoronaManager::BrnSubmissionInterface* lpCoronaSubmissionInterface )
{
    // @0x822DC03C: the model comes out of the graphics record; every other register is a
    // straight forward of this function's own parameter. DWARF names the result
    // lbModelSubmittedForRender (GenerateDispatchLists' local, BrnPropEntityModule.cpp:2197): ARTIST's
    // corona loop below is the tail of those source lines (:2216..:2290), outlined on this build.
    const bool lbModelSubmittedForRender = RenderModel( lpPropGraphics->mpPropModel,
                                                        lpTransform,
                                                        lpDispatchFrame,
                                                        lCameraViewProjection,
                                                        lCameraPosition,
                                                        lfLodDistanceZoomScale,
                                                        liModelOnlyDisplayList,
                                                        liOpaqueList,
                                                        liTransparentList,
                                                        lbRenderingEnvironmentMap,
                                                        lbUseZOnlyRendering,
                                                        lpShaderLodInfo );

    // @0x822DC078..0x822DC08C: coronas only when the caller asked for them AND the model
    // survived its distance cull.
    if ( lbRenderCoronas && lbModelSubmittedForRender )
    {
        // @0x822DC090..0x822DC0C8: the collection's table size bounds the prop type id (the assert's
        // line, 0xB44 = 2884, and its text are the image's, 0x8201CD40).
        CGS_ASSERT_AT( luPropTypeId < mVFXPropCollection->GetTableSize(),
                       "Prop TypeId not in Vfx prop table. If new props have been added, be sure to rebuild the particles bundle",
                       CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 2884 );

        // @0x822DC0CC: `slwi r11, r30, 4` over the caller's table (GenerateDispatchLists fetches it once).
        const BrnParticle::VFXProp* lpVFXProp = &lpaProps[ luPropTypeId ];                       // :2216
        CGS_ASSERT_AT( lpVFXProp != 0, "lpVFXProp != NULL", CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 2887 );

        const BrnParticle::VFXPropState* lpVFXPropState = lpVFXProp->GetState( 0 );              // :2225

        for ( u32 luCoronaLoop = 0; luCoronaLoop < lpVFXPropState->muNumCoronas; ++luCoronaLoop ) // :2222
        {
            BrnParticle::VFXCoronaType* lpCoronaType = &lpVFXPropState->mpCoronaType[ luCoronaLoop ];   // :2238
            CGS_ASSERT_AT( lpCoronaType != 0, "lpCoronaType != NULL", CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 2908 );

            // @0x822DC180..0x822DC1D0: the corona's world matrix, the splat-first affine product (Mult
            // with the rows the loop never reads dead): position row x * right + pos, + y * up, + z * at; at row
            // without the translation.
            const Matrix44Affine lCoronaMatrix = lpCoronaType->mTransform * ( *lpTransform );           // :2242
            const Vector3 lDirectionToCorona = lCoronaMatrix.Pos() - lCameraPosition;                    // :2244

            // @0x822DC1D4..0x822DC1EC: the corona is submitted only when the camera is in front of its plane
            // (`vsubfp128`, `vmsum3fp128`, `vcmpgefp128.` against a zero vector, then `bne` past the submission).
            if ( !( rw::math::vpu::Dot( lDirectionToCorona, lCoronaMatrix.At() ) >= rw::math::vpu::GetVecFloat_Zero() ) )
            {
                BrnParticle::VFXCoronaTypeData* lpCoronaTypeData = lpCoronaType->GetTypeData();          // :2253
                f32 lfTimeLerpPosition;                                                                   // :2256
                f32 lfAlphaLerpValue;                                                                     // :2257
                const f32 lfTimeOn = lpCoronaTypeData->GetTimeOn();                                       // :2258
                const f32 lfTimeOff = lpCoronaTypeData->GetTimeOff();                                     // :2259

                // @0x822DC1FC..0x822DC298: a corona with neither an on nor an off time is always on (0.0f and 1.0f
                // are the image's header words 0x82001CC0 / 0x82001C98); otherwise the clock (the master time plus
                // the corona's offset, wrapped by Modulo into the on + off period) ramps it up over the on time and
                // down over the off time.
                if ( lfTimeOn == 0.0f && lfTimeOff == 0.0f )
                {
                    lfAlphaLerpValue = 1.0f;
                }
                else
                {
                    const f32 lfCurrentTime = rw::math::vpu::Modulo(                                       // :2271
                        rw::math::vpu::VecFloat( lpCoronaTypeData->GetMasterTime() + lpCoronaType->GetTimeOffset() ),
                        rw::math::vpu::VecFloat( lfTimeOn + lfTimeOff ) );
                    if ( lfCurrentTime > lfTimeOn )
                    {
                        lfTimeLerpPosition = ( lfCurrentTime - lfTimeOn ) / lfTimeOff;
                        lfAlphaLerpValue = rw::math::fpu::Lerp< f32 >( 1.0f, 0.0f, lfTimeLerpPosition );
                    }
                    else
                    {
                        lfTimeLerpPosition = lfCurrentTime / lfTimeOn;
                        lfAlphaLerpValue = rw::math::fpu::Lerp< f32 >( 0.0f, 1.0f, lfTimeLerpPosition );
                    }
                }

                // @0x822DC29C..0x822DC2C8: the size range (min, max) goes through a Vector2 on the stack, the type
                // through GetCoronaType's out-of-line copy (0x822A4418, argument evaluation right to left).
                lpCoronaSubmissionInterface->AddPropCorona( lCoronaMatrix.Pos(), lCoronaMatrix.At(),
                                                            rw::math::fpu::Vector2Template< f32 >( lpCoronaTypeData->GetSizeMin(),
                                                                                                    lpCoronaTypeData->GetSizeMax() ),
                                                            lfAlphaLerpValue,
                                                            lpCoronaTypeData->GetCoronaType() );
            }
        }
    }
}

// =============================================================================
// GenerateDispatchLists  @ 0x822FB4F0  (774 insns; BrnPropEntityModule.cpp:2530-ish --
// the asserts carry lines 2551 / 2554 / 2584 / 2638 / 2693 / 2707 / 2721 / 2724 / 2725)
//
// Walk the frustum-visible prop id array WorldModule::FilterFrustumTestResults filled and
// submit each one: a whole prop through RenderPropAndCoronas, a smashed prop's part
// through RenderModel, all bracketed by one instanced-collection pass.
// =============================================================================
void
PropEntityModule::GenerateDispatchLists(
    PropEntityIO::InputBuffer_Dispatch*                    lpInput,
    const CgsContainers::Array<CgsSceneManager::EntityId, 5400u>&         laVisiblePropEntityArray,
    Matrix44::InParam                                      lCameraViewProjection,
    Vector3::InParam                                       lCameraPosition,
    f32                                                    lfMainCameraZoomFactor,
    const ShaderLodInfo*                                   lpShaderLodInfo,
    s32                                                    liModelOnlyDisplayList,
    s32                                                    liOpaqueList,
    s32                                                    liTransparentList,
    bool                                                   lbRenderingEnvironmentMap,
    bool                                                   lbRenderCoronas )
{
    lpInput->LockForRead();

    // DWARF BrnPropEntityModule.cpp:2135..2152 (the function-level locals).
    bool lbUseZOnlyRendering;
    CgsResource::ResourcePtr< Renderable > lResourcePointer;
    DispatchFrame* lpDispatchFrame = lpInput->GetDispatchFrame();
    ShadowMap*     lpShadowMap     = lpInput->GetShadowMap();
    BrnCoronaManager::BrnSubmissionInterface* lpCoronaSubmissionInterface = lpInput->GetCoronaSubmissionInterface();   // DWARF :2140

    // @0x822FB59C / @0x822FB5D4 (cpp:2551 / 2554). The console fires two NON-GATING asserts
    // here and falls through either way: "Invalid (NULL) Corona Submission Interface" at
    // BrnPropEntityModule.cpp:2551 (0x9F7) and "lpShadowMap" at :2554 (0x9FA).
    CGS_ASSERT_AT( lpCoronaSubmissionInterface != 0, "Invalid (NULL) Corona Submission Interface" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 2551);   // 0x822FB5B4..0x822FB5CC (li r5,0x9F7)
    CGS_ASSERT_AT( lpShadowMap != 0, "lpShadowMap" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 2554);

    // @0x822FB5F8..0x822FB618: the shadow map's two bytes, ANDed. ARTIST loads both through the
    // pointer straight after the non-gating assert, with no null test in between.
    lbUseZOnlyRendering = lpShadowMap->IsRenderingShadowMap() &&
                          lpShadowMap->IsUsingZOnlyRenderingPath();

    // @0x822FB618: 1.0f / (zoom * zoom). Every callee multiplies a SQUARED distance by it.
    const f32 lfMainCameraZoomFactorSquared = lfMainCameraZoomFactor * lfMainCameraZoomFactor;
    const f32 lfLodDistanceZoomScale = 1.0f / lfMainCameraZoomFactorSquared;

    s32 liNumVisibleEntities = laVisiblePropEntityArray.GetLength();

    CgsGraphics::ModelInstanceCollector::BeginInstanceCollection(
        lpDispatchFrame, &lCameraViewProjection,
        liModelOnlyDisplayList, liOpaqueList, liTransparentList,
        0xFFu, lbUseZOnlyRendering );

    // @0x822FB688: the VFX prop table is fetched ONCE, outside the loop, and handed to
    // every RenderPropAndCoronas call (which re-fetches the collection itself for the
    // bounds check): DWARF's lpaProps.
    const BrnParticle::VFXProp* const lpaProps = mVFXPropCollection->GetTable();

    s32 liInstanceCount;
    s32 liZoneIndex;
    s32 liLoop;
    Matrix44Affine lMatrix;

    for ( liLoop = 0; liLoop < liNumVisibleEntities; ++liLoop )
    {
        // @0x822FB794 (cpp:2584).
        CGS_ASSERT_AT( laVisiblePropEntityArray[ liLoop ].GetOwner() == BrnWorld::E_ENTITYTYPE_PROP ||
                       laVisiblePropEntityArray[ liLoop ].GetOwner() == KU8_ENTITYTYPE_REPLAY_PROP,
                       "PropEntityModule is trying to render something that isn't a prop" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 2584);

        // @0x822FB7E0: replay ids are only ever looked at while the replay is running.
        if ( !mbInReplay && laVisiblePropEntityArray[ liLoop ].GetOwner() == KU8_ENTITYTYPE_REPLAY_PROP )
        {
            continue;
        }

        const CgsSceneManager::EntityId lEntityId = laVisiblePropEntityArray[ liLoop ];

        if ( lEntityId.GetPartIndex() == 0 )
        {
            if ( lEntityId.GetOwner() != KU8_ENTITYTYPE_REPLAY_PROP )
            {
                // ---- a whole, unsmashed prop (@0x822FB82C..0x822FBA04) -----------
                PropEntityID lEntityID( lEntityId );

                PropEntityInstance* lpProp = mZoneManager.GetProp( lEntityID );

                const u32 luTypeId = lpProp->GetTypeId();
                liZoneIndex = lpProp->GetZone();

                // @0x822FB870 (cpp:2605).
                CGS_ASSERT_AT( liZoneIndex > -1, "liZoneIndex > -1" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 2605);

                // @0x822FB890..0x822FB8EC: during a replay a prop whose cell the recording covers is skipped.
                if ( mbInReplay )
                {
                    const BrnPhysics::Props::PropCellId lCellId =
                        BrnPhysics::Props::PropZoneData::GetCellId( lpProp->GetWorldTransform().Pos().GetX().GetFloat(),
                                                                    lpProp->GetWorldTransform().Pos().GetZ().GetFloat() );
                    if ( mPropEntitySerialiser.GetStaticLayout()->mLiveFrame.IsCellActive(
                             ( static_cast< u32 >( lCellId.GetX() ) << 16 ) | static_cast< u32 >( lCellId.GetZ() ) ) )
                    {
                        continue;
                    }
                }

                // @0x822FB8F0..0x822FB908: the prop's index within its zone.
                liInstanceCount = lEntityId.GetEntityIndex() - mZoneManager.GetStartIndexOfZone( static_cast< u16 >( liZoneIndex ) );

                const BrnPhysics::Props::PropGraphics* lpPropGraphics =
                    mPropGraphicsManager.GetPropGraphics( luTypeId );
                if ( lpPropGraphics == 0 )
                {
                    continue;
                }

                // @0x822FB944..0x822FB97C: and a prop the recording did not add to the scene.
                if ( mbInReplay )
                {
                    if ( !mPropEntitySerialiser.GetStaticLayout()->mLiveFrame.IsPropAddedToScene( liZoneIndex, liInstanceCount ) )
                    {
                        continue;
                    }
                }

                // @0x822FB97C (cpp:2638).
                CGS_ASSERT_AT( !lpProp->IsSmashed(), "!lpProp->IsSmashed()" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 2638);

                RenderPropAndCoronas( lpPropGraphics, &lpProp->GetWorldTransform(), luTypeId,
                                      lpDispatchFrame, lCameraViewProjection, lCameraPosition,
                                      lfLodDistanceZoomScale,
                                      liModelOnlyDisplayList, liOpaqueList, liTransparentList,
                                      lbRenderingEnvironmentMap, lpShaderLodInfo, lbRenderCoronas,
                                      lpaProps, lbUseZOnlyRendering,
                                      lpCoronaSubmissionInterface );
            }
            else
            {
                // ---- a recorded replay prop (@0x822FBA0C..0x822FBA70) ------
                // The console hands the visible entity's packed word straight through (0x822FBA50
                // `lwz r4, 0(r11)` after a second operator[]): no PropEntityID constructor, so no owner
                // tripwire (the owner here is the replay prop owner, 34). lEntityID is DWARF's :2175 local
                // (a scope with operator[] and no constructor). RenderReplayProp is X360-only (no DWARF);
                // its first parameter could be the raw EntityId instead (header lead).
                PropEntityID lEntityID;
                lEntityID.mEntityId = laVisiblePropEntityArray[ liLoop ];
                RenderReplayProp( lEntityID, lpDispatchFrame,
                                  lCameraViewProjection, lCameraPosition, lfLodDistanceZoomScale,
                                  liModelOnlyDisplayList, liOpaqueList, liTransparentList,
                                  lbRenderingEnvironmentMap, lpShaderLodInfo, lbRenderCoronas,
                                  lpaProps, lbUseZOnlyRendering, lpCoronaSubmissionInterface );
            }
        }
        else
        {
            // ---- a part of a smashed prop (@0x822FBA74..0x822FBDF0) ----------
            u32 luTypeId;
            u32 luPartId;

            if ( lEntityId.GetOwner() != KU8_ENTITYTYPE_REPLAY_PROP )
            {
                if ( mbInReplay )
                {
                    continue;
                }

                PropEntityID lEntityID( lEntityId );

                PropPartEntityInstance* lpPart = mZoneManager.GetPart( lEntityID );
                CGS_ASSERT_AT( lpPart != 0, "lpPart != NULL" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 2693);

                lMatrix = lpPart->mWorldTransform;
                luTypeId = lpPart->muTypeId;
                luPartId = lpPart->muPartId;
            }
            else
            {
                // @0x822FBB20..0x822FBCD0: a recorded replay part.
                CGS_ASSERT_STREAM_AT( lEntityId.GetEntityIndex() < mPropEntitySerialiser.GetStaticLayout()->mLiveFrame.maPartPositions.muLength,
                                      "Part index: " << lEntityId.GetEntityIndex() << " Entity id: " << CgsDev::E_PRINTMODE_HEXONCE
                                      << static_cast< u32 >( lEntityId )
                                      << " Num recorded parts: " << mPropEntitySerialiser.GetStaticLayout()->mLiveFrame.maPartPositions.muLength
                                      << " Num Parts in scene: " << muReplayPartsInScene << "\n",
                                      CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 2707 );
                luTypeId = mPropEntitySerialiser.GetStaticLayout()->mLiveFrame.maPartTypes[ static_cast< u8 >( lEntityId.GetEntityIndex() ) ];
                luPartId = mPropEntitySerialiser.GetStaticLayout()->mLiveFrame.maPartIds[ static_cast< u8 >( lEntityId.GetEntityIndex() ) ];
                lMatrix = mPropEntitySerialiser.GetStaticLayout()->mLiveFrame.GetPartTransform( static_cast< u8 >( lEntityId.GetEntityIndex() ) );
            }

            // ---- shared part tail (@0x822FBCD4..0x822FBDF0) ------------------
            const BrnPhysics::Props::PropGraphics* lpPropGraphics =
                mPropGraphicsManager.GetPropGraphics( luTypeId );
            if ( lpPropGraphics == 0 )
            {
                continue;
            }

            CGS_ASSERT_AT( luPartId <
                            GetPropPhysicsDataHeader()->GetType( luTypeId )->GetNumberOfParts(),
                        "liPartTypeId < mpPropPhysicsDataHeader->GetType( liPropTypeId )->muNumberOfParts" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 2721);

            const BrnPhysics::Props::PropPartGraphics* lpPartGraphics =
                &lpPropGraphics->mpParts[ luPartId ];
            CGS_ASSERT_AT( lpPartGraphics != 0, "lpPartGraphics != NULL" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 2724);
            CGS_ASSERT_AT( lpPartGraphics->mpPropModel != 0, "lpPartGraphics->mpPropModel != NULL" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 2725);

            RenderModel( lpPartGraphics->mpPropModel, &lMatrix, lpDispatchFrame,
                         lCameraViewProjection, lCameraPosition, lfLodDistanceZoomScale,
                         liModelOnlyDisplayList, liOpaqueList, liTransparentList,
                         lbRenderingEnvironmentMap, lbUseZOnlyRendering, lpShaderLodInfo );
        }
    }

    CgsGraphics::ModelInstanceCollector::EndInstanceCollection();
    lpInput->UnlockForRead();

    // @0x822FBE20..0x822FC0C4: every 60th frame rescore the overhead signs and billboards near the player
    // (the main view only: the env-map face passes lbRenderCoronas = false).
    if ( lbRenderCoronas )
    {
        if ( --miFramesUntilUpdateVisibleSigns <= 0 )
        {
            mVisibleOverheadSigns.Clear();

            for ( liLoop = 0; liLoop < liNumVisibleEntities; ++liLoop )
            {
                if ( laVisiblePropEntityArray[ liLoop ].GetOwner() == KU8_ENTITYTYPE_REPLAY_PROP )
                {
                    continue;
                }

                PropEntityID lEntityID( laVisiblePropEntityArray[ liLoop ] );
                if ( lEntityID.IsPart() )
                {
                    continue;
                }

                const PropEntityInstance* lpProp = mZoneManager.GetProp( lEntityID );
                const BrnPhysics::Props::PropTypeData* lpType = GetPropPhysicsDataHeader()->GetType( lpProp->GetTypeId() );

                // @0x822FBF94..0x822FBFA8: `lbz 0x4A(prop) ; rlwinm 26,26 ; bne` skips a prop with KU_MOVED_BIT set.
                if ( ( lpProp->mu8Flags & KU_MOVED_BIT ) == 0 && ( lpType->IsOverheadSign() || lpType->IsBillboard() ) )
                {
                    if ( mVisibleOverheadSigns.IsFull() )
                    {
                        continue;
                    }

                    const rw::math::vpu::VecFloat lvfDistanceSquared =
                        rw::math::vpu::MagnitudeSquared( mPlayerPosition - lpProp->GetWorldTransform().Pos() );
                    if ( lvfDistanceSquared <= KVF_VISIBLE_SIGN_INFO_RADIUS_SQUARED )
                    {
                        BrnGui::OverheadSignScore* lpSignScore = mVisibleOverheadSigns.Grow();
                        lpSignScore->mWorldSpacePosition = lpProp->GetWorldTransform().Pos();
                        lpSignScore->muEntityIndex = lEntityID.GetEntityIndex();
                        lpSignScore->mWorldSpacePosition = lpSignScore->mWorldSpacePosition + ( lpType->IsBillboard() ? KVF_DISPLACEMENT_FOR_BILLBOARD_SCORES : KVF_DISPLACEMENT_FOR_OVERHEAD_SIGN_SCORES );
                    }
                }
            }

            miFramesUntilUpdateVisibleSigns = KI_UPDATE_VISIBLE_SIGNS_FREQUENCY;
        }
    }
}

} // namespace BrnWorld

#undef CGS_ARTIST_FILE_CGSMODEL_H
