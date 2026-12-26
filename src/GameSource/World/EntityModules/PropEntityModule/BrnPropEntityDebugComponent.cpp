// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. PropEntityDebugComponent::RenderModuleStats 0x822DE3F8): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include <xtl.h>
// ============================================================================
// Bodies for the prop-entity-module debug overlay, reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Construct           @ 0x822A96A8
//   Draw                @ 0x822A9770
//   GetName             @ 0x822A9740
//   OnActivate          @ 0x822C52C8
//   RenderCellGrid      @ 0x822EFF48
//   RenderHUD           @ 0x822FC108
//   RenderInertiaBoxes  @ 0x822DC520
//   RenderModuleStats   @ 0x822DE3F8
//   RenderProps         @ 0x822DCBF8
//   RenderPropStats     @ 0x822DDAE8
//   RenderTrafficLights @ 0x822DD868
//   RenderWorld         @ 0x822EFEB8
//
// The X360 compiler inlines every helper these functions called -- the zone/prop walk
// (mZoneManager.GetProp + the per-zone start/count tables), the rwmath vector ops
// (RwMath::MagnitudeSquared / IsValid / vector subtract), the CgsDev::StrStream stat
// builders, and the rwcollision volume primitive draws -- and folds them into VMX
// intrinsics + flat asserts. This reconstruction RE-ROLLS them back into the clean idiomatic
// source: the X360 pseudocode/asm is authority for the control flow (which flag gates which pass,
// the zone/prop iteration, the distance + state culls, the colours, the stat fields, the line
// numbers/strings of the asserts) and the member offsets; the call SHAPES + de-inlined helper names
// follow the project idiom (cf. the sibling TriggerEntityModuleDebugComponent). Authority for
// declaration shape is the DecFIGS DWARF.
//
// DISTANCE CONSTANTS (X360 .rdata floats squared into the compare): the volume passes cull
// at MagnitudeSquared > 900 == 30^2 (KF_MAX_DIST_FOR_VOLUME_RENDERING == 30); the stat pass
// culls at > 400 == 20^2 (KF_MAX_DIST_FOR_STAT_RENDERING == 20).

#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS // ARTIST 0x822CA148 uses this ResourcePtr header spelling.
#include "GameSource/World/EntityModules/PropEntityModule/BrnPropEntityDebugComponent.h"

#include "GameSource/World/EntityModules/PropEntityModule/BrnPropEntityModule.h"   // PropEntityModule
#undef CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS
#include "GameSource/World/EntityModules/PropEntityModule/BrnPropZoneManager.h"     // PropZoneManager (GetProp / GetNumberOf*)
#include "GameSource/World/EntityModules/PropEntityModule/BrnPropEntityInstance.h"  // PropEntityInstance / EPropState
#include "SharedClasses/Physics/Props/BrnPropPhysicsDataHeader.h"                   // PropPhysicsDataHeader / PropTypeData
#include "SDKs/EATech/rwcollision/volume_debug_access.h"                            // rw::collision::Volume (Draw)
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h" // 3D draws
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h" // 2D draws
#include "GameShared/GameClasses/Development/CgsStrStream.h"                         // CgsDev::StrStream
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                                  // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                             // CgsCore::SPrintf
#include "rw/rwcore_structs.h"                                                      // rw::RGBA
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"  // CgsDev::DebugInterface (RenderProps)
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"        // CgsDev::DebugRender::DrawText
#include "rw/math/fpu/trig.h"                                                       // rw::math::fpu::ACos
#include "rw/math/vpu/matrix44affine_operation.h"                                   // Matrix44Affine operator*
#include <cstring>                                                                  // strlen
#include <cmath>                                                                    // acosf (Lean angle stat)
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/PropEntityModule/BrnPropEntityDebugComponent.cpp"
#define CGS_ARTIST_FILE_BRNPROPZONEMANAGER_H "..\\..\\..\\GameSource\\World/EntityModules/PropEntityModule/BrnPropZoneManager.h"
#define CGS_ARTIST_FILE_BRNPROPENTITYINSTANCE_H "..\\..\\..\\GameSource\\World\\EntityModules\\PropEntityModule\\BrnPropEntityInstance.h"
#define CGS_ARTIST_FILE_CGSENTITYID_H "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsEntityId.h"

namespace BrnWorld
{
    namespace
    {
        // World-space render distances (the squared form is what the X360 compares).
        const f32 KF_MAX_DIST_FOR_STAT_RENDERING   = 20.0f;   // DWARF :29, ARTIST 0x82014AA8
        const f32 KF_MAX_DIST_FOR_VOLUME_RENDERING = 30.0f;   // :30, 0x82014AAC

        // RwMath::IsValid(transform): every lane of all four rows is finite (the X360
        // per-row, per-lane vcmpeqfp self-compare == "not NaN", ANDed over the four rows).
        // Used only to fire a debug assert; resolved by ADL to rw::math::vpu::IsValid
        // (matrix44affine_operation.h), the exact four-row form the asm emits.
        using ::rw::math::vpu::IsValid;

    }

    // ARTIST loads this 16-byte vector at 0x82FAD600 in RenderInertiaBox (0x822C54E0). The CRT
    // initialiser 0x82C4C270 (table slot 0x82CD04C0) splats flt_82014A8C (1.5) into it. DWARF
    // BrnPropEntityDebugComponent.cpp:407 `const VecFloat lScale`, in namespace BrnWorld itself.
    const VecFloat lScale( 1.5f );

    // @ 0x822A96A8. Run the base DebugComponent ctor, stash the owning module, clear every
    // render flag, default the cell-grid zoom to 1.0 and the slow-refresh frame counter to 0.
    // (The leading "BaseCollisionGenerator::Destruct" call in the pseudocode is the
    // COMDAT-folded DebugComponent::Construct.)
    void PropEntityDebugComponent::Construct(PropEntityModule* lpPropEntityModule)
    {
        CgsDev::DebugComponent::Construct();   // ARTIST 0x822A96C4 (folded at 0x8284CB38)
        CGS_ASSERT_AT(lpPropEntityModule != 0, "lpPropEntityModule != NULL", CGS_ARTIST_FILE, 50);
        mpPropEntityModule = lpPropEntityModule;

        mbRenderProps         = false;   // +0x38
        mbRenderPropStats     = false;   // +0x39
        mbRenderPartStats     = false;   // +0x3A
        mbRenderModuleStats   = false;   // +0x3B
        mbRenderCellGrid      = false;   // +0x3C
        mbRenderInertiaBoxes  = false;   // +0x3D
        mbRenderTrafficLights = false;   // +0x3E

        mfCellGridZoom        = 1.0f;    // +0x40
        muFrameCountForUpdate = 0;       // +0x50
    }

    // @ 0x822A9740.
    const char* PropEntityDebugComponent::GetName() const
    {
        return "Prop Entity Module";
    }

    // @ 0x822A9758 -- the "Reset props" debug-menu action callback (registered in OnActivate
    // as RegisterFunction(&ResetProps, this, ...); the DebugUI invokes it with lpUserData == the
    // component `this`). It flips the owning module's streaming state to E_RESET_UNLOADING so the
    // module unloads + reloads every prop zone next frame.
    //
    // X360 body (single store, no branch):
    //   lwz   r11, 0x34(r3)          ; lpUserData->mpPropEntityModule
    //   li    r9, 2                  ; E_RESET_UNLOADING
    //   stwx  r9, r11, 0xD3200       ; module->meStreamingMode = E_RESET_UNLOADING
    void PropEntityDebugComponent::ResetProps(void* lpUserData)
    {
        PropEntityDebugComponent* lpComponent = static_cast<PropEntityDebugComponent*>(lpUserData);
        lpComponent->mpPropEntityModule->meStreamingMode = PropEntityModule::E_RESET_UNLOADING;
    }

    // @ 0x822EFEB8. World-space (3D) debug pass -- each sub-pass gated on its own flag.
    void PropEntityDebugComponent::RenderWorld(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        if (mbRenderProps)
        {
            RenderProps(lpDisplay);
        }
        if (mbRenderPropStats)
        {
            RenderPropStats(lpDisplay);
        }
        if (mbRenderInertiaBoxes)
        {
            RenderInertiaBoxes(lpDisplay);
        }
        if (mbRenderTrafficLights)
        {
            RenderTrafficLights(lpDisplay);
        }
    }

    // @ 0x822FC108. Screen-space (2D) debug pass -- module stats + the cell-grid map.
    void PropEntityDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        if (mbRenderModuleStats)
        {
            RenderModuleStats(lpDisplay);
        }
        if (mbRenderCellGrid)
        {
            RenderCellGrid(lpDisplay);
        }
    }

    // @ 0x822EFF48. Loaded-cell quads, the used-slot prop markers, then the
    // player's actual position. The original indexes maProps by the used-slot
    // bit directly; it does not multiply that index by the per-zone capacity.
    void PropEntityDebugComponent::RenderCellGrid(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        const f32 KF_CELL_WIDTH = 100.0f;
        const f32 KF_CELL_DEPTH = 100.0f;

        mMapDimensions.Set(1000.0f / mfCellGridZoom, 1000.0f / mfCellGridZoom);
        mScreenSize = lpDisplay->GetVirtualScreenSize();
        mfAspect = mScreenSize.GetX() / mScreenSize.GetY();   // 0x822EFFD4..0x822F0008

        // The id is unused, but the range asserts of GetCellId still run.
        BrnPhysics::Props::PropCellId lPlayerCellId = BrnPhysics::Props::PropZoneData::GetCellId(mpPropEntityModule->mPlayerPosition);
        (void)lPlayerCellId;

        for (s32 liLoadedCellIndex = 0;
             liLoadedCellIndex < mpPropEntityModule->mZoneManager.mCellManager.miNumLoadedCells;
             ++liLoadedCellIndex)
        {
            PropCellRecord lCell = mpPropEntityModule->mZoneManager.mCellManager.maCells[liLoadedCellIndex];
            BrnPhysics::Props::PropCellId lCellId = lCell.GetId();

            Vector3 lTopLeftCellPos     = BrnPhysics::Props::PropZoneData::GetCellWorldPos(lCellId);
            Vector3 lTopRightCellPos    = lTopLeftCellPos + Vector3(KF_CELL_WIDTH, 0.0f, 0.0f);
            Vector3 lBottomRightCellPos = lTopRightCellPos + Vector3(0.0f, 0.0f, KF_CELL_DEPTH);
            Vector3 lBottomLeftCellPos  = lBottomRightCellPos + Vector3(-KF_CELL_WIDTH, 0.0f, 0.0f);

            Vector2 laPoints[4];
            laPoints[0] = ToCellGridScreenCoords(lTopLeftCellPos);
            laPoints[1] = ToCellGridScreenCoords(lTopRightCellPos);
            laPoints[2] = ToCellGridScreenCoords(lBottomRightCellPos);
            laPoints[3] = ToCellGridScreenCoords(lBottomLeftCellPos);

            if (lCell.IsActive())
            {
                lpDisplay->DrawSolidConvexPolygon(laPoints, 4, rw::RGBA(0, 255, 0, 50));
            }
            else
            {
                lpDisplay->DrawWirePolygon(laPoints, 4, rw::RGBA(255, 255, 255, 255));
            }
        }

        for (s32 liPropIndex = mpPropEntityModule->mZoneManager.maUsedProps.GetFirstNonZeroBit();
             liPropIndex != -1;
             liPropIndex = mpPropEntityModule->mZoneManager.maUsedProps.GetNextNonZeroBit(liPropIndex))
        {
            PropEntityInstance* lpProp = &mpPropEntityModule->mZoneManager.maProps[liPropIndex];
            Vector3 lPos = lpProp->GetWorldTransform().Pos();

            if ((lpProp->mu8Flags & KU_ADDED_TO_CONTACT_GEN_BIT) != 0)
            {
                lpDisplay->DrawCircle(ToCellGridScreenCoords(lPos), 2.0f, 3, rw::RGBA(255, 0, 0, 255));
            }
            else
            {
                lpDisplay->DrawCircle(ToCellGridScreenCoords(lPos), 2.0f, 3, rw::RGBA(255, 255, 255, 255));
            }
        }

        lpDisplay->DrawCircle(ToCellGridScreenCoords(mpPropEntityModule->mPlayerPosition), 5.0f, 5, rw::RGBA(255, 0, 0, 255));
    }

    // @ 0x822C52C8. Register the render toggles, the cell-grid zoom (with a 0.1 step), the
    // "Reset props" action, and the owning module's override / online / progression tuning
    // flags with the debug menu.
    void PropEntityDebugComponent::OnActivate()
    {
        DebugComponent::OnActivate();

        RegisterFunction(&PropEntityDebugComponent::ResetProps, this, "Reset props");

        RegisterVariable(&mbRenderProps,         "Render prop collision volumes");
        RegisterVariable(&mbRenderPropStats,     "Render the stats for each prop");
        RegisterVariable(&mbRenderPartStats,     "Render the stats for each part");
        RegisterVariable(&mbRenderModuleStats,   "Render PropEntityModule stats");
        RegisterVariable(&mbRenderCellGrid,      "Render cell grid");

        RegisterVariable(&mfCellGridZoom,        "Cell grid zoom");
        SetStep(&mfCellGridZoom, 0.1f);

        RegisterVariable(&mbRenderTrafficLights, "Render props marked as Traffic Lights");

        CGS_ASSERT_AT(mpPropEntityModule != 0, "mpPropEntityModule != NULL", CGS_ARTIST_FILE, 290);   // ARTIST 0x822C53B8

        RegisterVariable(&mpPropEntityModule->mbUseOverrides,          "Overrides...", "Use Overrides");
        RegisterVariable(&mpPropEntityModule->mfOverrideLeanThreshold, "Overrides...", "Override Lean Threshold");
        RegisterVariable(&mpPropEntityModule->mfOverrideMoveThreshold, "Overrides...", "Override Move Threshold");
        RegisterVariable(&mpPropEntityModule->mfOverrideSmashThreshold,"Overrides...", "Override Smash Threshold");

        RegisterVariable(&mpPropEntityModule->mbCurrentlyOnline,       "Currently online");
        RegisterVariable(&mbRenderInertiaBoxes,                        "Render Inertia Boxes");
        RegisterVariable(&mpPropEntityModule->mbAllowPropProgression,  "Allow prop progression");
    }

    // @ 0x822C54C0. Draw ONE inertia box for a collision volume: from the volume's box extent
    // (lCentre) and a broadcast scale (lfExtent = mass), compute the three
    // principal half-extents of the equivalent solid-box inertia tensor and draw that box (white)
    // under the prop/part world transform. Called once per prop or part by RenderInertiaBoxes.
    //
    // The X360 body is a pure VMX cascade: it forms a Newton-refined reciprocal of the extent,
    // scales it by lfExtent, then for each axis takes sqrt(K * (sum of the other two lane terms -
    // this lane term)) -- the standard box inertia-diagonal shape (Ixx ~ y^2+z^2, etc.) inverted
    // back into an equivalent-box half-extent -- zero-guarding each sqrt, assembles the three into
    // the box max corner, negates it (sign-bit XOR) for the min corner, and calls
    // DrawBox(min, max, lTransform, white).
    //
    // The X360 loads the four-lane scale from unk_82FAD600. Its image bytes are zero, but the raw
    // CRT-bank writer at 0x82C4C270 stores a splat of flt_82014A8C (1.5) into that vector. The leaf
    // boundary is 0x82C4C270..0x82C4C294; no direct call or absolute pointer-table entry was found,
    // so startup registration/execution remains unresolved. Preserve a mutable source shadow and
    // the producer gap instead of treating the image-zero bytes as proof of an original no-op.
    void PropEntityDebugComponent::RenderInertiaBox(CgsDev::Debug3DImmediateRender* lpDisplay,
                                                    Matrix44Affine::InParam lTransform, Vector3 lInertia,
                                                    VecFloat lMass)
    {
        Vector3 lHalfDimensions;
        Vector3 lDiag = lInertia / lMass;
        Vector3 lExtent;

        lHalfDimensions.SetZero();
        lHalfDimensions.SetX(rw::math::vpu::Sqrt(lScale * (lDiag.GetY() + lDiag.GetZ() - lDiag.GetX())));
        lHalfDimensions.SetY(rw::math::vpu::Sqrt(lScale * (lDiag.GetZ() + lDiag.GetX() - lDiag.GetY())));
        lHalfDimensions.SetZ(rw::math::vpu::Sqrt(lScale * (lDiag.GetX() + lDiag.GetY() - lDiag.GetZ())));

        lpDisplay->DrawBox(-lHalfDimensions, lHalfDimensions, lTransform, rw::RGBA(255, 255, 255, 255));
    }

    // @ 0x822DC3D8. Translate into player-relative XZ space, shift the map by
    // half its world dimensions, normalise, then scale to the current virtual screen.
    Vector2 PropEntityDebugComponent::ToCellGridScreenCoords(Vector3 lWorldPos)
    {
        Vector3 lPlayerRelative = lWorldPos - mpPropEntityModule->mPlayerPosition;
        Vector2 lScreenPos(lPlayerRelative.GetX(), lPlayerRelative.GetZ());

        lScreenPos.X() += mMapDimensions.X() * 0.5f;
        lScreenPos.Y() += mMapDimensions.Y() * 0.5f;
        lScreenPos.X() /= mMapDimensions.X();
        lScreenPos.Y() /= mMapDimensions.Y();
        lScreenPos.X() *= mScreenSize.X();
        lScreenPos.Y() *= mScreenSize.Y();

        return lScreenPos;
    }

    // @ 0x822DC520. For every prop within the volume-render distance and not yet smashed,
    // draw the inertia box of each of its (or its parts') collision volumes.
    void PropEntityDebugComponent::RenderInertiaBoxes(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        u32 luPropId;
        u32 luZoneId;
        u32 luPropsInZone;
        Matrix44Affine lMatrix;
        u32 luTypeId;
        const PropEntityInstance* lpPropInstance;
        const BrnPhysics::Props::PropTypeData* lpPropTypeData;
        const BrnPhysics::Props::PropPartTypeData* lpPartTypeData;
        const PropPartEntityInstance* lpPartInstance;

        for (luZoneId = 0; luZoneId < KU_MAX_ZONES; ++luZoneId)
        {
            luPropsInZone = mpPropEntityModule->mZoneManager.GetNumberOfPropsInZone(static_cast<u16>(luZoneId));

            for (luPropId = 0; luPropId < luPropsInZone; ++luPropId)
            {
                lpPropInstance = mpPropEntityModule->mZoneManager.GetProp(static_cast<u16>(luZoneId), luPropId);

                if (rw::math::vpu::MagnitudeSquared(lpDisplay->GetCameraPosition() - lpPropInstance->GetWorldTransform().Pos())
                    > KF_MAX_DIST_FOR_VOLUME_RENDERING * KF_MAX_DIST_FOR_VOLUME_RENDERING)
                {
                    continue;
                }

                const bool mbBroken = lpPropInstance->IsSmashed();
                luTypeId = lpPropInstance->GetTypeId();
                lpPropTypeData = mpPropEntityModule->mpPropPhysicsDataHeader->GetType(luTypeId);

                if (mbBroken)
                {
                    for (s32 liPartIndex = 0; liPartIndex < lpPropTypeData->muNumberOfParts; ++liPartIndex)
                    {
                        lpPartTypeData = &lpPropTypeData->GetParts()[liPartIndex];
                        lpPartInstance = &mpPropEntityModule->mZoneManager.maParts[lpPropInstance->GetFirstPartIndex() + liPartIndex];

                        CGS_ASSERT_AT(rw::math::vpu::IsValid(lpPartInstance->mWorldTransform),
                                   "RwMath::IsValid(lpPartInstance->mWorldTransform)", CGS_ARTIST_FILE, 381);
                        lMatrix = lpPartInstance->mWorldTransform;
                        RenderInertiaBox(lpDisplay, lMatrix, lpPartTypeData->GetInertia(), lpPartTypeData->GetMass());
                    }
                }
                else
                {
                    CGS_ASSERT_AT(rw::math::vpu::IsValid(lpPropInstance->GetWorldTransform()),
                               "RwMath::IsValid(lpPropInstance->GetWorldTransform())", CGS_ARTIST_FILE, 391);
                    lMatrix = lpPropInstance->GetWorldTransform();
                    RenderInertiaBox(lpDisplay, lMatrix, lpPropTypeData->mInertia, lpPropTypeData->mfMass);
                }
            }
        }
    }

    // @ 0x822DCBF8. For every prop in every loaded zone, within the volume-render distance:
    // draw its per-instance label, a "Mass:" (+conditional "Lean angle:") text stat, each of
    // its whole-prop collision volumes (or, when the prop has broken into parts, the per-part
    // volumes) composed with the volume's own relative transform, and a bounding hollow sphere.
    void PropEntityDebugComponent::RenderProps(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        u32 luPropId;
        u32 luZoneId;
        u32 luPropsInZone;
        u32 luCollisionVolumeId;
        Matrix44Affine lMatrix;
        u32 luTypeId;
        const PropEntityInstance* lpPropInstance;
        const BrnPhysics::Props::PropTypeData* lpPropTypeData;
        const BrnPhysics::Props::PropPartTypeData* lpPartTypeData;
        const PropPartEntityInstance* lpPartInstance;

        for (luZoneId = 0; luZoneId < KU_MAX_ZONES; ++luZoneId)
        {
            luPropsInZone = mpPropEntityModule->mZoneManager.GetNumberOfPropsInZone(static_cast<u16>(luZoneId));

            for (luPropId = 0; luPropId < luPropsInZone; ++luPropId)
            {
                lpPropInstance = mpPropEntityModule->mZoneManager.GetProp(static_cast<u16>(luZoneId), luPropId);

                if (rw::math::vpu::MagnitudeSquared(lpDisplay->GetCameraPosition() - lpPropInstance->GetWorldTransform().Pos())
                    > KF_MAX_DIST_FOR_VOLUME_RENDERING * KF_MAX_DIST_FOR_VOLUME_RENDERING)
                {
                    continue;
                }

                if (lpPropInstance->GetInstanceID() != 0)
                {
                    char lacBuffer[128];
                    CgsCore::SPrintf(lacBuffer, 128, "ID: %u", lpPropInstance->GetInstanceID());
                    const Vector3 lTextPos(0.0f, 2.0f, 0.0f);
                    lpDisplay->DrawText(lpPropInstance->GetWorldTransform().Pos() + lTextPos, lacBuffer, 16.0f);
                }
                else
                {
                    const Vector3 lTextPos(0.0f, 2.0f, 0.0f);
                    lpDisplay->DrawText(lpPropInstance->GetWorldTransform().Pos() + lTextPos, "generated_instance", 16.0f);
                }

                const bool mbBroken = lpPropInstance->IsSmashed();
                luTypeId = lpPropInstance->GetTypeId();
                lpPropTypeData = mpPropEntityModule->mpPropPhysicsDataHeader->GetType(luTypeId);

                if (mbBroken)
                {
                    for (s32 liPartIndex = 0; liPartIndex < lpPropTypeData->muNumberOfParts; ++liPartIndex)
                    {
                        lpPartTypeData = &lpPropTypeData->GetParts()[liPartIndex];
                        lpPartInstance = &mpPropEntityModule->mZoneManager.maParts[lpPropInstance->GetFirstPartIndex() + liPartIndex];

                        CGS_ASSERT_AT(rw::math::vpu::IsValid(lpPartInstance->mWorldTransform),
                                   "RwMath::IsValid(lpPartInstance->mWorldTransform)", CGS_ARTIST_FILE, 500);
                        lMatrix = lpPartInstance->mWorldTransform;

                        CgsDev::DebugInterface lInt;
                        CgsDev::SimpleStrStream lStr;
                        lStr << "Mass: " << lpPartTypeData->GetMass();
                        lInt.GetRender().DrawText(lMatrix.Pos(), lStr.GetBuffer(), 10.0f, rw::RGBA(255, 255, 255, 255));

                        for (luCollisionVolumeId = 0; luCollisionVolumeId < lpPartTypeData->GetNumberOfVolumes(); ++luCollisionVolumeId)
                        {
                            rw::collision::Volume* lpVolume = lpPartTypeData->GetCollisionVolume(luCollisionVolumeId);
                            Matrix44Affine* lpRelativeTransform = lpVolume->GetRelativeTransform();
                            // The part's own transform, loaded again for each volume (0x822DD28C..0x822DD2A4), not lMatrix.
                            Matrix44Affine lVolumeMatrix = *lpRelativeTransform * lpPartInstance->mWorldTransform;
                            // ARTIST fetches the volume a second time for the call (0x822DD33C, 0x822DD340).
                            Draw(lpPartTypeData->GetCollisionVolume(luCollisionVolumeId), lpDisplay, lVolumeMatrix);
                        }

                        lpDisplay->DrawHollowSphere(lMatrix.Pos(), lpPartTypeData->GetBoundingRadius(), rw::RGBA(255, 255, 255, 255));
                    }
                }
                else
                {
                    CgsDev::SimpleStrStream lStr;

                    CGS_ASSERT_AT(rw::math::vpu::IsValid(lpPropInstance->GetWorldTransform()),
                               "RwMath::IsValid(lpPropInstance->GetWorldTransform())", CGS_ARTIST_FILE, 530);
                    lMatrix = lpPropInstance->GetWorldTransform();

                    lStr << "Mass: " << lpPropTypeData->mfMass << "\n";

                    if (lpPropTypeData->mu8JointType == 1 || lpPropTypeData->mu8JointType == 2)
                    {
                        lStr << "Lean angle: " << rw::math::fpu::ACos(lpPropTypeData->mfMaxJointAngleCos);
                        lpDisplay->DrawHollowSphere(rw::math::vpu::TransformPoint(lpPropTypeData->mJointLocator, lMatrix), 1.0f,
                                                    rw::RGBA(255, 255, 255, 255));
                    }

                    lpDisplay->DrawText(lMatrix.Pos(), lStr.GetBuffer(), 10.0f);

                    for (luCollisionVolumeId = 0; luCollisionVolumeId < lpPropTypeData->GetNumberOfVolumes(); ++luCollisionVolumeId)
                    {
                        rw::collision::Volume* lpVolume = lpPropTypeData->GetCollisionVolume(luCollisionVolumeId);
                        Matrix44Affine* lpRelativeTransform = lpVolume->GetRelativeTransform();
                        Matrix44Affine lVolumeMatrix = *lpRelativeTransform * lMatrix;
                        Draw(lpVolume, lpDisplay, lVolumeMatrix);
                    }

                    lpDisplay->DrawHollowSphere(lMatrix.Pos(), lpPropTypeData->mfSphereRadius, rw::RGBA(255, 255, 255, 255));
                }
            }
        }
    }

    // @ 0x822DD868. For every prop whose type is flagged as a traffic light, within the
    // render distance, draw an "ID: %u" marker at the prop.
    void PropEntityDebugComponent::RenderTrafficLights(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        u32 luPropId;
        u32 luZoneId;
        u32 luPropsInZone;
        u32 luTypeId;
        const PropEntityInstance* lpPropInstance;
        const BrnPhysics::Props::PropTypeData* lpPropTypeData;

        for (luZoneId = 0; luZoneId < KU_MAX_ZONES; ++luZoneId)
        {
            luPropsInZone = mpPropEntityModule->mZoneManager.GetNumberOfPropsInZone(static_cast<u16>(luZoneId));

            for (luPropId = 0; luPropId < luPropsInZone; ++luPropId)
            {
                lpPropInstance = mpPropEntityModule->mZoneManager.GetProp(static_cast<u16>(luZoneId), luPropId);
                luTypeId = lpPropInstance->GetTypeId();
                lpPropTypeData = mpPropEntityModule->mpPropPhysicsDataHeader->GetType(luTypeId);

                if (!lpPropTypeData->IsTrafficLight()
                    || rw::math::vpu::MagnitudeSquared(lpDisplay->GetCameraPosition() - lpPropInstance->GetWorldTransform().Pos())
                       > KF_MAX_DIST_FOR_VOLUME_RENDERING * KF_MAX_DIST_FOR_VOLUME_RENDERING)
                {
                    continue;
                }

                if (lpPropInstance->GetInstanceID() != 0)
                {
                    char lacBuffer[128];
                    CgsCore::SPrintf(lacBuffer, 128, "ID: %u", lpPropInstance->GetInstanceID());
                    const Vector3 lTextPos(0.0f, 1.0f, 0.0f);
                    lpDisplay->DrawText(lpPropInstance->GetWorldTransform().Pos() + lTextPos, lacBuffer, 16.0f);
                }
                else
                {
                    const Vector3 lTextPos(0.0f, 1.0f, 0.0f);
                    lpDisplay->DrawText(lpPropInstance->GetWorldTransform().Pos() + lTextPos, "generated_instance", 16.0f);
                }
            }
        }
    }

    // @ 0x822DDAE8. For every prop within the (closer) stat-render distance, draw a multi-line
    // stat read-out at the prop origin. An intact prop draws one block (entity id / index /
    // instance id / type); a broken prop (state >= E_SMASHED) draws one "entity id / index"
    // block per part instead. All read-outs are drawn at text size 12.0.
    void PropEntityDebugComponent::RenderPropStats(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        u32 luPropId;
        u32 luZoneId;
        u32 luPropsInZone;
        Matrix44Affine lMatrix;
        u32 luTypeId;
        const PropEntityInstance* lpPropInstance;
        const BrnPhysics::Props::PropTypeData* lpPropTypeData;

        for (luZoneId = 0; luZoneId < KU_MAX_ZONES; ++luZoneId)
        {
            luPropsInZone = mpPropEntityModule->mZoneManager.GetNumberOfPropsInZone(static_cast<u16>(luZoneId));

            for (luPropId = 0; luPropId < luPropsInZone; ++luPropId)
            {
                lpPropInstance = mpPropEntityModule->mZoneManager.GetProp(static_cast<u16>(luZoneId), luPropId);

                if (lpPropInstance == 0
                    || rw::math::vpu::MagnitudeSquared(lpDisplay->GetCameraPosition() - lpPropInstance->GetWorldTransform().Pos())
                       > KF_MAX_DIST_FOR_STAT_RENDERING * KF_MAX_DIST_FOR_STAT_RENDERING)
                {
                    continue;
                }

                luTypeId = lpPropInstance->GetTypeId();
                lpPropTypeData = mpPropEntityModule->mpPropPhysicsDataHeader->GetType(luTypeId);

                CGS_ASSERT_AT(rw::math::vpu::IsValid(lpPropInstance->GetWorldTransform()),
                           "RwMath::IsValid(lpPropInstance->GetWorldTransform())", CGS_ARTIST_FILE, 662);
                lMatrix = lpPropInstance->GetWorldTransform();

                if (!lpPropInstance->IsSmashed())
                {
                    static const u32 KU_STRING_BUFFER_SIZE = 1000;
                    static const f32 KF_TEXT_SIZE = 12.0f;   // 0x82014A58

                    char lacStringBuffer[KU_STRING_BUFFER_SIZE];
                    CgsDev::StrStream lOutputStream(lacStringBuffer, KU_STRING_BUFFER_SIZE);
                    Vector3 lTextVec;

                    lTextVec = lMatrix.Pos();
                    lOutputStream.Reset();

                    PropEntityID lEntityId;
                    lEntityId.Set(mpPropEntityModule->mZoneManager.GetStartIndexOfZone(static_cast<u16>(luZoneId)) + luPropId, 0);

                    lOutputStream << "Entity id: " << CgsDev::E_PRINTMODE_HEXONCE << lEntityId.GetValue()
                                  << "\nIndex: " << lEntityId.GetEntityIndex()
                                  << "\nInstance id: " << lpPropInstance->GetInstanceID()
                                  << "\nType: " << lpPropInstance->GetTypeId();
                    CGS_ASSERT_AT(strlen(lOutputStream.GetBuffer()) < KU_STRING_BUFFER_SIZE,
                               "strlen(lOutputStream.GetBuffer()) < KU_STRING_BUFFER_SIZE", CGS_ARTIST_FILE, 690);

                    lpDisplay->DrawText(lTextVec, lOutputStream.GetBuffer(), KF_TEXT_SIZE);
                }
                else
                {
                    for (s32 liPartIndex = 0; liPartIndex < lpPropTypeData->muNumberOfParts; ++liPartIndex)
                    {
                        static const u32 KU_STRING_BUFFER_SIZE = 1000;
                        static const f32 KF_TEXT_SIZE = 12.0f;   // 0x82014A58

                        char lacStringBuffer[KU_STRING_BUFFER_SIZE];
                        CgsDev::StrStream lOutputStream(lacStringBuffer, KU_STRING_BUFFER_SIZE);
                        Vector3 lTextVec;

                        PropPartEntityInstance* lpPart = mpPropEntityModule->mZoneManager.GetPart(
                            static_cast<u16>(luZoneId), static_cast<u16>(luPropId), static_cast<u16>(liPartIndex));

                        lTextVec = lpPart->mWorldTransform.Pos();
                        lOutputStream.Reset();

                        PropEntityID lEntityId;
                        lEntityId.Set(mpPropEntityModule->mZoneManager.GetStartIndexOfZone(static_cast<u16>(luZoneId)) + luPropId, liPartIndex);

                        lOutputStream << "Entity id: " << CgsDev::E_PRINTMODE_HEXONCE << lEntityId.GetValue() << "\n";
                        CGS_ASSERT_AT(strlen(lOutputStream.GetBuffer()) < KU_STRING_BUFFER_SIZE,
                                   "strlen(lOutputStream.GetBuffer()) < KU_STRING_BUFFER_SIZE", CGS_ARTIST_FILE, 720);

                        lpDisplay->DrawText(lTextVec, lOutputStream.GetBuffer(), KF_TEXT_SIZE);
                    }
                }
            }
        }
    }

    // @ 0x822DE3F8. The 2D module-wide stat panel: the used-prop / used-part pool counts, the
    // loaded-zone count, and a per-zone table of (zone id, #props, #parts). Refreshed on a slow
    // 30-frame cadence so the read-out stays legible -- the X360 recomputes muUsedProps (a1[18])
    // on frame 10 by POPCOUNTing the maUsedProps slot bitset, muUsedParts (a1[19]) on frame 20
    // from the maUsedParts bitset, and wraps the frame counter at 30; every frame it prints the
    // cached counts. (There is NO "used instances" field in the binary.)
    void PropEntityDebugComponent::RenderModuleStats(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        static const u32 KU_STRING_BUFFER_SIZE = 1000;
        static const f32 KF_TEXT_SIZE = 15.0f;   // 0x82014988

        char lacStringBuffer[KU_STRING_BUFFER_SIZE];
        CgsDev::StrStream lOutputStream(lacStringBuffer, KU_STRING_BUFFER_SIZE);
        Vector2 lPosition;
        u32 luIndex;
        u32 luNumberOfProps;
        u32 luNumberOfParts;
        const char* KAC_LOADED_ZONES_SPACING = "                 ";

        lPosition.Set(500.0f, 80.0f);

        // One counter is recounted per tick (0x822DE440..0x822DE9A8): 10 the used props, 20 the used parts, 30 wraps.
        ++muFrameCountForUpdate;
        switch (muFrameCountForUpdate)
        {
            case 10:
                muUsedProps = 0;
                {
                    s32 liIndex = mpPropEntityModule->mZoneManager.maUsedProps.GetFirstNonZeroBit();
                    while (liIndex != -1)
                    {
                        liIndex = mpPropEntityModule->mZoneManager.maUsedProps.GetNextNonZeroBit(liIndex);
                        ++muUsedProps;
                    }
                }
                break;

            case 20:
                muUsedParts = 0;
                {
                    s32 liIndex = mpPropEntityModule->mZoneManager.maUsedParts.GetFirstNonZeroBit();
                    while (liIndex != -1)
                    {
                        liIndex = mpPropEntityModule->mZoneManager.maUsedParts.GetNextNonZeroBit(liIndex);
                        ++muUsedParts;
                    }
                }
                break;
        }

        if (muFrameCountForUpdate == 30)
        {
            muFrameCountForUpdate = 0;
        }

        lOutputStream << " Used props: " << muUsedProps << " Used parts: " << muUsedParts
                      << " Zones loaded: " << mpPropEntityModule->muNumberOfLoadedZones;
        lpDisplay->DrawText(lOutputStream.GetBuffer(), lPosition.X(), lPosition.Y(), KF_TEXT_SIZE, rw::RGBA(255, 255, 255, 255));
        CGS_ASSERT_AT(strlen(lOutputStream.GetBuffer()) < KU_STRING_BUFFER_SIZE,
                   "strlen( lOutputStream.GetBuffer() ) < KU_STRING_BUFFER_SIZE", CGS_ARTIST_FILE, 863);
        lOutputStream.Reset();

        lpDisplay->DrawText(lOutputStream.GetBuffer(), lPosition.X(), lPosition.Y(), KF_TEXT_SIZE, rw::RGBA(255, 255, 255, 255));

        lPosition.Set(500.0f, 100.0f);
        lOutputStream.Reset();
        lOutputStream << "              Zone ID    Number of Props    Number of Parts \n";
        lOutputStream << "Loaded Zones:    ";
        lpDisplay->DrawText(lOutputStream.GetBuffer(), lPosition.X(), lPosition.Y(), KF_TEXT_SIZE, rw::RGBA(255, 255, 255, 255));
        CGS_ASSERT_AT(strlen(lOutputStream.GetBuffer()) < KU_STRING_BUFFER_SIZE,
                   "strlen( lOutputStream.GetBuffer() ) < KU_STRING_BUFFER_SIZE", CGS_ARTIST_FILE, 880);
        lOutputStream.Reset();

        // The rows sit 90 to the right of the header and step down 16 (0x822DEBD0..0x822DEC0C, 0x822DEE34..0x822DEE68).
        lPosition.X() += 90.0f;

        for (luIndex = 0; luIndex < KU_MAX_ZONES; ++luIndex)
        {
            luNumberOfProps = mpPropEntityModule->mZoneManager.GetNumberOfPropsInZone(static_cast<u16>(luIndex));
            luNumberOfParts = mpPropEntityModule->mZoneManager.GetNumberOfPartsInZone(static_cast<u16>(luIndex));

            if (luNumberOfProps != 0 || luNumberOfParts != 0)
            {
                lOutputStream << luIndex << "             " << luNumberOfProps << "                    " << luNumberOfParts << "\n"
                              << KAC_LOADED_ZONES_SPACING;

                lPosition.Y() += 16.0f;

                CgsDev::RGBA lTextColour;
                if (luNumberOfProps > 300)
                {
                    lTextColour = rw::RGBA(255, 0, 0, 255);
                }
                else
                {
                    lTextColour = rw::RGBA(255, 255, 255, 255);
                }

                lpDisplay->DrawText(lOutputStream.GetBuffer(), lPosition.X(), lPosition.Y(), KF_TEXT_SIZE, lTextColour);
                CGS_ASSERT_AT(strlen(lOutputStream.GetBuffer()) < KU_STRING_BUFFER_SIZE,
                           "strlen( lOutputStream.GetBuffer() ) < KU_STRING_BUFFER_SIZE", CGS_ARTIST_FILE, 910);
                lOutputStream.Reset();
            }
        }

        CGS_ASSERT_AT(strlen(lOutputStream.GetBuffer()) < KU_STRING_BUFFER_SIZE,
                   "strlen( lOutputStream.GetBuffer() ) < KU_STRING_BUFFER_SIZE", CGS_ARTIST_FILE, 915);
    }

    // @ 0x822A9770. Draw a single collision volume under a world transform, in the debug
    // colour for its primitive type. The volume's relative transform is composed with the
    // prop world transform before drawing (folded into the VMX matrix multiply in the asm).
    void PropEntityDebugComponent::Draw(rw::collision::Volume* lpVolume,
                                        CgsDev::Debug3DImmediateRender* lpDisplay,
                                        Matrix44Affine::InParam lTransform) const
    {
        // Case order from ARTIST's blocks (0x822A97E4 box, 0x822A9850 capsule, 0x822A98FC sphere, 0x822A9930 cylinder).
        switch (lpVolume->GetType())
        {
            case rw::collision::VOLUMETYPEBOX:
            {
                Vector3 lHalfDimensions(lpVolume->mBoxData.mfHx, lpVolume->mBoxData.mfHy, lpVolume->mBoxData.mfHz);
                lpDisplay->DrawSolidBox(-lHalfDimensions, lHalfDimensions, lTransform, rw::RGBA(255, 255, 255, 255));
                lpDisplay->DrawBox(-lHalfDimensions, lHalfDimensions, lTransform, rw::RGBA(0, 0, 0, 255));
                break;
            }

            case rw::collision::VOLUMETYPECAPSULE:
            {
                Vector3 lHalfDimensions(0.0f, 0.0f, 0.0f);
                const f32 lfRadius = lpVolume->GetRadius();
                lHalfDimensions.SetX(lfRadius);
                lHalfDimensions.SetY(lfRadius);
                lHalfDimensions.SetZ(lpVolume->mCapsuleData.mfHalfHeight);
                lpDisplay->DrawSolidBox(-lHalfDimensions, lHalfDimensions, lTransform, rw::RGBA(0, 0, 255, 255));   // 0xFFFF0000
                lpDisplay->DrawBox(-lHalfDimensions, lHalfDimensions, lTransform, rw::RGBA(0, 0, 0, 255));
                break;
            }

            case rw::collision::VOLUMETYPESPHERE:
            {
                const f32 lfRadius = lpVolume->GetRadius();
                lpDisplay->DrawSphere(lTransform.Pos(), lfRadius, rw::RGBA(255, 255, 255, 255));
                lpDisplay->DrawHollowSphere(lTransform.Pos(), lfRadius, rw::RGBA(0, 0, 0, 255));   // 0x822A9918
                break;
            }

            case rw::collision::VOLUMETYPECYLINDER:
            {
                Vector3 lHalfDimensions(0.0f, 0.0f, 0.0f);
                const f32 lfRadius = lpVolume->GetRadius();
                lHalfDimensions.SetX(lfRadius);
                lHalfDimensions.SetY(lfRadius);
                lHalfDimensions.SetZ(lpVolume->mCylinderData.mfHalfHeight);
                lpDisplay->DrawSolidBox(-lHalfDimensions, lHalfDimensions, lTransform, rw::RGBA(0, 255, 0, 255));
                lpDisplay->DrawBox(-lHalfDimensions, lHalfDimensions, lTransform, rw::RGBA(0, 0, 0, 255));
                break;
            }

            default:
                CGS_FAIL_AT("Collision volume very confused about what type it is... corrupted?", CGS_ARTIST_FILE, 999);
                break;
        }
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNPROPZONEMANAGER_H
#undef CGS_ARTIST_FILE_BRNPROPENTITYINSTANCE_H
#undef CGS_ARTIST_FILE_CGSENTITYID_H
