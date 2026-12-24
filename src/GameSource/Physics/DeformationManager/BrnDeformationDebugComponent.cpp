// BrnPhysics::Deformation::DeformationDebugComponent -- bodies for the deformation-rig debug
// visualiser/editor, reconstructed from BURNOUT_X360_ARTIST.XEX (offset + branch authority) with
// class shape / names from the DecFIGS DWARF (BrnDeformationDebugComponent.h:131/149).
//
//   GetExtent                       @ 0x825DEC50  (DeformationAxisAlignedBox)
//   Construct                       @ 0x82606480
//   Update                          @ 0x82623178
//   RenderWorld                     @ 0x82606548
//   OnActivate                      @ 0x82623198
//   CompressSelectedRig_MaxDrivetime@ 0x82607160
//   DrawDetachedWheels              @ 0x825DED20
//   DetachPart                      @ 0x825B97F8
//   OnCompressionChange             @ 0x825DF2E0
//   OnCompressionPresetChange       @ 0x826073A8
//   OnSelectedRigChange             @ 0x825DF408
//   OnSelectedSensorChange          @ 0x825DF310
//   OnSelectedPointChange           @ 0x825DF688
//   OnPointPositionChange           @ 0x825B98F8
//
// The component is the file-scope static the DeformationManager constructs/registers. It derives from
// CgsDev::DebugComponent; the trailing folded `BaseCollisionGenerator::Destruct(this)` the X360 emits
// in Construct/OnActivate is the base CgsDev::DebugComponent::Construct() (the X360 image folds trivial
// bodies onto one shared address -- same convention as CgsLanguageManagerDebugComponent.cpp).
//
// The change/select/function callbacks are registered with the debug menu as plain C function pointers
// (VariableCallbackFunction = void(*)(void*,void*) / DebugCallbackFunction = void(*)(void*)); the X360
// passes the component as the user-data argument, which each callback casts back to a component.

// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. DeformationDebugComponent::OnSelectedRigChange 0x825DF408): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include <float.h>
#include "GameSource/Physics/DeformationManager/BrnDeformationDebugComponent.h"
#include "GameSource/Physics/DeformationManager/BrnDeformationManager.h"                          // DeformationManager
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h"         // DeformableObject + debug accessors
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPartPool.h"       // KF_PART_EXTRA_GRAVITY (DWARF h:34)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformationSensor.h"        // DeformationSensor
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h"  // StreamedDeformationSpec
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnIKBodyPart.h"               // IKBodyPart
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnTagPoint.h"                 // TagPoint
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnIKDrivenPoint.h"            // IKDrivenPoint
#include "SharedClasses/Physics/Deformation/BrnIKBodyPartSpec.h"                                  // IKBodyPartSpec
#include "SharedClasses/Physics/Deformation/BrnTagPointSpec.h"                                    // TagPointSpec (detach threshold / init pos)
#include "SharedClasses/Physics/Deformation/BrnDeformationJointSpec.h"                            // DeformationJointSpec (DrawAxis basis)
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"                     // VehiclePhysics, Wheel, EVehicleDrivenWheel
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehicleAttribs.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/Wheel.h"                              // Wheel (mu8State / mPosition)
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"      // Debug3DImmediateRender draw API
#include "GameShared/GameClasses/Geometric/Primitives/CgsAxisAlignedBox.h"                       // CgsGeometric::AxisAlignedBox
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"                               // CgsGeometric::Sphere (GetLocalSphereCentre)
#include "GameShared/GameClasses/Core/CgsAssert.h"                                                // CGS_ASSERT
#include "rw/rwcore_structs.h"                                                                    // rw::RGBA
#include "rw/math/vpu/matrix44affine_operation.h"                                                 // OrthoNormalize3x3, TransformVector/Point
#include "rw/math/fpu/scalar_operation.h"                                                         // rw::math::fpu::Abs
#include "rw/math/vpu/vector3_operation.h"                                                        // Cross, Subtract, MagnitudeSquared

#include <cmath>   // std::fabs
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#define CGS_ARTIST_FILE_WHEEL_H "..\\..\\..\\GameSource\\Physics/VehicleManager/VehiclePhysics/Wheel.h"
namespace renderengine { extern u32 guPresentCount; }

// ARTIST compiled this file through the GameSource unity (string 0x820924B8).
#define KAC_DEFORMATION_DEBUG_COMPONENT_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/DeformationManager/BrnDeformationDebugComponent.cpp"

namespace BrnPhysics
{
namespace Deformation
{
    // These three methods are header-inline in the console build.  They are emitted here because
    // the host header deliberately keeps Sphere incomplete at DeformationSensor's declaration.
    void DeformationSensor::SetLocalPosition(Vector3 lPosition)
    {
        mpLocalSpaceSphere->mData.SetVector3(lPosition);
    }

    void DeformationSensor::UpdateWorldPosition(Matrix44Affine lVehicleTransform)
    {
        const __vector4 vLocal = mpLocalSpaceSphere->mData.mV;
        __vector4 vWorld = __vmaddfp(lVehicleTransform.xAxis.mV, __vspltw(vLocal, 0), lVehicleTransform.wAxis.mV);
        vWorld = __vmaddfp(lVehicleTransform.yAxis.mV, __vspltw(vLocal, 1), vWorld);
        vWorld = __vmaddfp(lVehicleTransform.zAxis.mV, __vspltw(vLocal, 2), vWorld);
        mpWorldSpaceSphere->mData.SetVector3(Vector3(vWorld));
    }

    // ==============================================================================================
    // MOVED OUT on 2026-08-03 (task #116) to BrnDeformationDebugComponent_Construct.cpp, verbatim:
    //   DeformationSensor::GetLocalSphereCentre / DeformationManager::GetDeformableObject
    //   DeformationDebugComponent::Construct              @0x82606480
    //   DeformationDebugComponent::OnSelectedRigChange    @0x825DF408
    //   DeformationDebugComponent::OnSelectedSensorChange @0x825DF310
    // WHY: PhysicsModule::Construct @0x825AE308 was a live empty stub; un-stubbing it needs
    // DeformationManager::Construct, which constructs this component. THIS TU cannot be mounted --
    // a MEASURED trial link (task #116, M2) put it at 53 unresolved externals, 25 of them from
    // OnActivate and 12 from RenderWorld (the debug-menu registration + Debug3DImmediateRender
    // surface). NONE of the 53 came from the three functions above: the Construct chain needs
    // nothing this TU does not already have. TO RE-MERGE: close the 53, mount this TU, move back.
    // ==============================================================================================

    // =============================================================================================
    // Module-scope tuning globals (the debug menu registers / mutates these by &address). They are the
    // real game-tuning rodata, owned by the deformation-physics TUs (BrnDeformableObject_*.cpp). The
    // X360 OnActivate registers their addresses with the debug UI, so they MUST be the same objects the
    // physics reads -- declared extern here and resolved at link. NONE are fabricated values; the
    // component only registers/edits them.
    // =============================================================================================
    extern f32 kfNormalImpulseScale;
    extern f32 kfFrictionImpulseScale;
    extern f32 kfPartLinearDrag;
    extern f32 kfPartAngularDrag;
    extern f32 kfPartMaxLinearVelocity;
    extern f32 kfPartMaxAngularVelocity;
    extern f32 kfPartMass;
    extern f32 kfPartInertiaMultiplier;
    extern VecFloat K_LIMIT_STRESS_MULTIPLIER;     // BrnPhysicalBodyPart.cpp (VecFloat slots)
    extern VecFloat K_COLLISION_STRESS_MULTIPLIER;
    extern VecFloat KF_MAX_TOTAL_ANGULAR_VELOCITY_FOR_DETACHMENT;   // BrnDeformableObject.cpp
    extern VecFloat KF_ANGULAR_VELOCITY_DECAY;

    extern bool kbAllowDeformationDebug;
    extern bool kbAllowRandomPartDetachment;
    extern bool kbAllowDriveTimeDeformation;
    bool kbSlowMoDeformation = false;   // ARTIST .bss byte 0x82FB7DF3

    // The "render only this car part" selector (asm dword_82CDB49C); -1 == render all parts. Edited by
    // the "Render car part" debug variable; consulted by RenderWorld / DetachPart.
    s32 giDebugOnlyRenderThisCarPart = -1;   // ARTIST dword_82CDB49C

    namespace
    {
        // ---- debug-menu group / variable names (X360 .rdata literals) ----------------------------
        const char* const KPC_GROUP_COMPRESS = "Compress..";
        const char* const KPC_GROUP_RENDER   = "Rendering..";
        const char* const KPC_GROUP_SENSORS  = "Sensors & points..";
        const char* const KPC_GROUP_IMPULSE  = "Impulse scale..";
        const char* const KPC_GROUP_PARTS    = "Parts..";
        const char* const KPC_GROUP_FLAGS    = "Flags..";
        const char* const KPC_GROUP_DETACH   = "Detachment..";

        // ---- selector ranges (X360 immediates) ---------------------------------------------------
        const s32 KI_MAX_RIG_INDEX     = 27;          // sub_8282F598(rig, 0, 27)
        const s32 KI_MAX_SENSOR_INDEX  = 19;          // (selected sensor, 0..19)
        const s32 KI_MAX_POINT_INDEX   = 126;         // (selected point, 0..126)
        const s32 KI_NUM_COMPRESS_PRESETS = 2;        // SetRange(0, 2) on the preset selector

        // ---- compression presets ----------------------------------------------------------------
        enum ECompressPreset { E_COMPRESS_NONE = 0, E_COMPRESS_MAX_DRIVETIME = 1, E_COMPRESS_MAX_TOTAL = 2 };

        // RGBA debug colours (X360 packed ARGB immediates, passed straight to the renderer).
        // rw::RGBA takes (R,G,B,A); the comment is the X360 packed 0xAARRGGBB immediate.
        const rw::RGBA KRGBA_WHITE       = rw::RGBA(0xFFu, 0xFFu, 0xFFu, 0xFFu);   // 0xFFFFFFFF (-1)        point highlight / arrow / drivetime box
        const rw::RGBA KRGBA_GREEN       = rw::RGBA(0x00u, 0xFFu, 0x00u, 0xFFu);   // 0xFF00FF00 (r24)       tag-point marker triangle
        const rw::RGBA KRGBA_RED         = rw::RGBA(0xFFu, 0x00u, 0x00u, 0xFFu);   // 0xFFFF0000 (r25)       driven-point marker triangle
        const rw::RGBA KRGBA_BLUE        = rw::RGBA(0x00u, 0x00u, 0xFFu, 0xFFu);   // 0xFF0000FF             deformed box
        const rw::RGBA KRGBA_OFFSET      = rw::RGBA(0x00u, 0x7Fu, 0x00u, 0xFFu);   // 0xFF007F00 (r21)       skinning-offset lines (dark green)
        const rw::RGBA KRGBA_CONNECTION  = rw::RGBA(0x7Fu, 0x00u, 0x00u, 0xFFu);   // 0xFF7F0000 (r23)       driven-point connection lines (dark red)

        const f32 KF_DEBUG_SPHERE_RADIUS   = 0.1f;    // flt_82004014 (highlight-sphere radius)
        const f32 KF_DEBUG_TRIANGLE_RADIUS = 0.05f;   // flt_820047C8 (marker-triangle half-extent)

        // Transform a model-local POINT / DIRECTION into world space by the car transform. These are
        // exactly the canonical rw::math::vpu::TransformPoint (lp.x*Right + lp.y*Up + lp.z*At + Pos)
        // and TransformVector (the same FMA chain WITHOUT the +Pos translation) -- the vspltw128 +
        // vmaddfp128 cascades the X360 inlines (v127=Right, v126=Up, v125=At, v123=Pos). Local
        // forwarders keep the call sites short and unambiguous (the bare names would otherwise also
        // resolve via ADL straight into rw::math::vpu).
        inline Vector3 TransformPointToWorld(const Matrix44Affine& lrXform, const Vector3& lvLocal)
        {
            return rw::math::vpu::TransformPoint(lrXform, lvLocal);
        }
        inline Vector3 TransformDirectionToWorld(const Matrix44Affine& lrXform, const Vector3& lvLocal)
        {
            return rw::math::vpu::TransformVector(lrXform, lvLocal);
        }
    }

    // =============================================================================================
    // DeformationAxisAlignedBox::GetExtent  @ 0x825DEC50
    //
    // Return the box's signed extent along one of the six ENextSensorDirection axes. The X360 body is a
    // 6-case jump table: the even (POS_*) cases read the min corner (this+0), the odd (NEG_*) cases read
    // the max corner (this+16); the lane (x/y/z) follows the axis pair. The default returns zero.
    // =============================================================================================
    // ARTIST copies the corner through the stack first (0x825DEC88..0x825DEC94: lvx128 this+0 / this+0x10, stvx128,
    // lfs of the lane), i.e. the by-value Vector3 AxisAlignedBox::GetMin() / GetMax() (DWARF CgsAxisAlignedBox.h:52/:55,
    // CgsGeometric::AxisAlignedBox) that DeformationAxisAlignedBox inherits; the copy is spelt Vector3(mMin) / Vector3(mMax).
    // The default is GetVecFloat_Zero() through VecFloat::operator float (0x825DED0C vspltisw 0; stvx128; lfs).
    f32 DeformationAxisAlignedBox::GetExtent(ENextSensorDirection leAxis) const
    {
        switch ( leAxis )
        {
            case E_NSD_POS_XAXIS: return Vector3(mMin).GetX().GetFloat();
            case E_NSD_NEG_XAXIS: return Vector3(mMax).GetX().GetFloat();
            case E_NSD_POS_YAXIS: return Vector3(mMin).GetY().GetFloat();
            case E_NSD_NEG_YAXIS: return Vector3(mMax).GetY().GetFloat();
            case E_NSD_POS_ZAXIS: return Vector3(mMin).GetZ().GetFloat();
            case E_NSD_NEG_ZAXIS: return Vector3(mMax).GetZ().GetFloat();
            default:              return rw::math::vpu::GetVecFloat_Zero();
        }
    }

    // =============================================================================================
    // Update  @ 0x82623178
    //
    // If a rig is selected and it has a streamed deformation spec, recompute its drive-time limits.
    // =============================================================================================
    void DeformationDebugComponent::Update()
    {
        if ( mpSelectedRig && mpSelectedRig->mpDeformationSpec )
        {
            mpSelectedRig->CalculateDriveTimeLimits();
        }
    }

    // =============================================================================================
    // OnSelectedPointChange  @ 0x825DF688  (registered VariableCallbackFunction; static)
    //
    // The "Selected point" slider changed. Copy the selected point's position into the point sliders:
    // a tag point (index < live tag-point count) or, beyond that, a driven point.
    // =============================================================================================
    void DeformationDebugComponent::OnSelectedPointChange(void* /*lpValue*/, void* lpUserData)
    {
        DeformationDebugComponent* lpThis = static_cast<DeformationDebugComponent*>(lpUserData);

        // DWARF lists no rig local (lpThis :2221 only): the rig is read through lpThis.
        if ( lpThis->mpSelectedRig == 0 )
        {
            return;
        }

        // DWARF (_compile/BrnPhysicsUnity2.cpp): a TagPoint* lpPoint block (cpp:2228) then an
        // IKDrivenPoint* lpPoint block (cpp:2236); ARTIST 0x825DF6A0 tests the tag range first and
        // reads each lane in place through the const Vector3& GetPosition (lfs, no vector copy).
        // The friend component reads miNumTagPoints / maTagPoints / maDrivenPoints directly: DWARF
        // DeformableObject has no point accessors (the inline ones reorder the two loads).
        if ( lpThis->miSelectedPoint < lpThis->mpSelectedRig->miNumTagPoints )
        {
            TagPoint* lpPoint = &lpThis->mpSelectedRig->maTagPoints[lpThis->miSelectedPoint];
            lpThis->mfPointX = lpPoint->GetPosition().GetX();
            lpThis->mfPointY = lpPoint->GetPosition().GetY();
            lpThis->mfPointZ = lpPoint->GetPosition().GetZ();
        }
        else
        {
            IKDrivenPoint* lpPoint = &lpThis->mpSelectedRig->maDrivenPoints[
                lpThis->miSelectedPoint - lpThis->mpSelectedRig->miNumTagPoints];
            lpThis->mfPointX = lpPoint->GetPosition().GetX();
            lpThis->mfPointY = lpPoint->GetPosition().GetY();
            lpThis->mfPointZ = lpPoint->GetPosition().GetZ();
        }
    }

    // =============================================================================================
    // OnPointPositionChange  @ 0x825B98F8  (registered VariableCallbackFunction; static)
    //
    // One of the point X/Y/Z sliders changed. Write the new position back into the selected point (tag
    // or driven point, preserving the point's w/distance lane), then mark the rig deformed-this-frame.
    // =============================================================================================
    void DeformationDebugComponent::OnPointPositionChange(void* /*lpValue*/, void* lpUserData)
    {
        DeformationDebugComponent* lpThis = static_cast<DeformationDebugComponent*>(lpUserData);

        // DWARF (_compile/BrnPhysicsUnity2.cpp) lists only lpThis (cpp:2199) and a Vector3
        // temporary per arm: ARTIST 0x825B994C / 0x825B9958 / 0x825B9990 re-reads the rig through
        // lpThis after each store; the tag range is tested first (bge to the driven arm).
        if ( lpThis->miSelectedPoint < lpThis->mpSelectedRig->miNumTagPoints )
        {
            lpThis->mpSelectedRig->maTagPoints[lpThis->miSelectedPoint].SetPosition(
                Vector3( lpThis->mfPointX, lpThis->mfPointY, lpThis->mfPointZ ) );
        }
        else
        {
            // Driven point: keep the w lane (distance-to-A), overwrite xyz.
            lpThis->mpSelectedRig->maDrivenPoints[
                lpThis->miSelectedPoint - lpThis->mpSelectedRig->miNumTagPoints].SetPosition(
                Vector3( lpThis->mfPointX, lpThis->mfPointY, lpThis->mfPointZ ) );
        }

        lpThis->mpSelectedRig->SetDeformedThisFrameDebug();
    }

    // X360 0x825B9898.  The callback ignores the edited value pointer and writes the complete
    // component slider state into the selected sensor, preserving both sphere radii.
    void DeformationDebugComponent::OnSensorPositionChange(void* /*lpValue*/, void* lpUserData)
    {
        DeformationDebugComponent* lpThis = static_cast<DeformationDebugComponent*>(lpUserData);
        const Vector3 lSensorPosition(lpThis->mfSensorX, lpThis->mfSensorY, lpThis->mfSensorZ);
        lpThis->mpSelectedSensor->SetLocalPosition(lSensorPosition);
        lpThis->mpSelectedSensor->SetScratchAmount(lpThis->mfSensorScratch);
        lpThis->mpSelectedRig->SetDeformedThisFrameDebug();
    }

    // X360 0x825DF030.  Rebuild every local sensor position from its streamed rest position and
    // the six signed-axis compression limits, then transform the updated centre into world space.
    void DeformationDebugComponent::CompressSelectedRig(f32 lfCompressPosXAxis, f32 lfCompressNegXAxis,
                                                         f32 lfCompressPosYAxis, f32 lfCompressNegYAxis,
                                                         f32 lfCompressPosZAxis, f32 lfCompressNegZAxis)
    {
        mfCompressRightSide = lfCompressPosXAxis;
        mfCompressLeftSide  = lfCompressNegXAxis;
        mfCompressFloor     = lfCompressPosYAxis;
        mfCompressRoof      = lfCompressNegYAxis;
        mfCompressRear      = lfCompressPosZAxis;
        mfCompressFront     = lfCompressNegZAxis;

        // ARTIST 0x825DF038..0x825DF064 tests the rig and its spec, then re-reads both through this in the loop
        // condition (0x825DF2C4..0x825DF2D0: lwz 0x14(r3), lwz 0x18e0, lbz 0x652): the sensor count is not cached.
        if ( mpSelectedRig != 0 && mpSelectedRig->mpDeformationSpec != 0 )
        {
            for ( s32 liSensor = 0; liSensor < mpSelectedRig->mpDeformationSpec->GetNumDeformationSensors(); ++liSensor )
            {
                DeformationSensor* lpSensor = &mpSelectedRig->GetSensorDebug(liSensor);
                const SensorSpec* lpSpec = lpSensor->mpSpec;
                Vector3 lLocalPosition = rw::math::vpu::GetVector3_Zero();   // 0x825DF0CC
                Matrix44Affine lVehicleTransform;
                lLocalPosition = lpSpec->GetInitialOffset();

                // The six per-direction compression limits are scalars in the streamed spec (lvlx + vspltw at
                // 0x825DF154 / 0x825DF178 / ..): each axis adds the positive limit and subtracts the negative one.
                lLocalPosition.SetX(lLocalPosition.GetX() + lpSpec->GetCompressionLimit(E_NSD_POS_XAXIS) * lfCompressPosXAxis);
                lLocalPosition.SetX(lLocalPosition.GetX() - lpSpec->GetCompressionLimit(E_NSD_NEG_XAXIS) * lfCompressNegXAxis);
                lLocalPosition.SetY(lLocalPosition.GetY() + lpSpec->GetCompressionLimit(E_NSD_POS_YAXIS) * lfCompressPosYAxis);
                lLocalPosition.SetY(lLocalPosition.GetY() - lpSpec->GetCompressionLimit(E_NSD_NEG_YAXIS) * lfCompressNegYAxis);
                lLocalPosition.SetZ(lLocalPosition.GetZ() + lpSpec->GetCompressionLimit(E_NSD_POS_ZAXIS) * lfCompressPosZAxis);
                lLocalPosition.SetZ(lLocalPosition.GetZ() - lpSpec->GetCompressionLimit(E_NSD_NEG_ZAXIS) * lfCompressNegZAxis);

                mpSelectedRig->GetTransform(lVehicleTransform);   // read before the sensor is written (0x825DF270)
                lpSensor->SetLocalPosition(lLocalPosition);
                lpSensor->UpdateWorldPosition(lVehicleTransform);
            }
        }
    }

    // =============================================================================================
    // CompressSelectedRig_MaxDrivetime  @ 0x82607160
    //
    // For each of the six box directions, binary-narrow the compression scale toward the drive-time
    // limit: starting from the deformed box's per-axis extent, keep compressing (CompressSelectedRig +
    // UpdateDeformedBBox) while the |extent| is still shrinking and the scale is below ~0.99. The X360
    // reads the deformed box's two corners (model frame) and the drive-time limit box.
    // =============================================================================================
    void DeformationDebugComponent::CompressSelectedRig_MaxDrivetime()
    {
        if ( mpSelectedRig )
        {
            const f32 KF_COMPRESS_STEP = 0.01f;   // DWARF :1760, 0x82002138

            for ( u8 lu8Axis = 0; lu8Axis < 6; ++lu8Axis )
            {
                ENextSensorDirection leAxis = static_cast<ENextSensorDirection>( lu8Axis );
                f32 lfCompression = 0.0f;
                DeformationAxisAlignedBox lDeformedBox;
                DeformationAxisAlignedBox lDrivetimeLimits;
                lDrivetimeLimits.mMin = mpSelectedRig->GetDriveTimeLimitsMin();
                lDrivetimeLimits.mMax = mpSelectedRig->GetDriveTimeLimitsMax();
                mpSelectedRig->GetDeformedBoundingBox( &lDeformedBox );

                f32 lfLastAbsDeformedBoxAlongAxis = FLT_MAX;   // 0x8208F5EC
                f32 lfDrivetimeLimitAlongAxis = rw::math::fpu::Abs( lDrivetimeLimits.GetExtent( leAxis ) );
                f32 lfDeformedBoxAlongAxis = lDeformedBox.GetExtent( leAxis );

                // Compress this side until the box is inside the drive-time limit or stops shrinking.
                while ( rw::math::fpu::Abs( lfDeformedBoxAlongAxis ) > lfDrivetimeLimitAlongAxis && lfCompression < 0.99000001f /* 0x820224B0 */ )
                {
                    lfCompression += KF_COMPRESS_STEP;

                    // DWARF :1762..:1767. The rig is uncompressed first; the call overwrites the sliders, so they are put back.
                    f32 lfCompressPosXAxis = mfCompressRightSide;
                    f32 lfCompressNegXAxis = mfCompressLeftSide;
                    f32 lfCompressPosYAxis = mfCompressFloor;
                    f32 lfCompressNegYAxis = mfCompressRoof;
                    f32 lfCompressPosZAxis = mfCompressRear;
                    f32 lfCompressNegZAxis = mfCompressFront;
                    CompressSelectedRig( 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f );
                    mfCompressRightSide = lfCompressPosXAxis;
                    mfCompressLeftSide  = lfCompressNegXAxis;
                    mfCompressFloor     = lfCompressPosYAxis;
                    mfCompressRoof      = lfCompressNegYAxis;
                    mfCompressRear      = lfCompressPosZAxis;
                    mfCompressFront     = lfCompressNegZAxis;

                    switch ( leAxis )
                    {
                        case E_NSD_POS_XAXIS:
                            CompressSelectedRig( lfCompression, mfCompressLeftSide, mfCompressFloor, mfCompressRoof, mfCompressRear, mfCompressFront );
                            break;
                        case E_NSD_NEG_XAXIS:
                            CompressSelectedRig( mfCompressRightSide, lfCompression, mfCompressFloor, mfCompressRoof, mfCompressRear, mfCompressFront );
                            break;
                        case E_NSD_POS_YAXIS:
                            CompressSelectedRig( mfCompressRightSide, mfCompressLeftSide, lfCompression, mfCompressRoof, mfCompressRear, mfCompressFront );
                            break;
                        case E_NSD_NEG_YAXIS:
                            CompressSelectedRig( mfCompressRightSide, mfCompressLeftSide, mfCompressFloor, lfCompression, mfCompressRear, mfCompressFront );
                            break;
                        case E_NSD_POS_ZAXIS:
                            CompressSelectedRig( mfCompressRightSide, mfCompressLeftSide, mfCompressFloor, mfCompressRoof, lfCompression, mfCompressFront );
                            break;
                        case E_NSD_NEG_ZAXIS:
                            CompressSelectedRig( mfCompressRightSide, mfCompressLeftSide, mfCompressFloor, mfCompressRoof, mfCompressRear, lfCompression );
                            break;
                        default:
                            break;
                    }

                    mpSelectedRig->UpdateDeformedBBoxDebug();
                    mpSelectedRig->GetDeformedBoundingBox( &lDeformedBox );
                    lfDeformedBoxAlongAxis = lDeformedBox.GetExtent( leAxis );

                    f32 lfAbsDeformedBoxAlongAxis = rw::math::fpu::Abs( lfDeformedBoxAlongAxis );   // DWARF :1914
                    if ( lfAbsDeformedBoxAlongAxis >= lfLastAbsDeformedBoxAlongAxis )
                    {
                        break;
                    }
                    lfLastAbsDeformedBoxAlongAxis = lfAbsDeformedBoxAlongAxis;
                }
            }

            mpSelectedRig->UpdateDeformedBBoxDebug();
        }
    }


    // =============================================================================================
    // OnCompressionChange  @ 0x825DF2E0  (registered VariableCallbackFunction; static)
    //
    // Any of the six compression sliders changed: re-apply the whole compression set to the selected rig
    // (a tail call -- the asm forwards straight to CompressSelectedRig with the six current slider values).
    // =============================================================================================
    void DeformationDebugComponent::OnCompressionChange(void* /*lpValue*/, void* lpUserData)
    {
        DeformationDebugComponent* lpThis = static_cast<DeformationDebugComponent*>(lpUserData);

        if ( lpThis->mpSelectedRig != 0 )
        {
            lpThis->CompressSelectedRig( lpThis->mfCompressRightSide, lpThis->mfCompressLeftSide,
                                         lpThis->mfCompressFloor,     lpThis->mfCompressRoof,
                                         lpThis->mfCompressRear,      lpThis->mfCompressFront );
        }
    }

    // =============================================================================================
    // OnCompressionPresetChange  @ 0x826073A8  (registered VariableCallbackFunction; static)
    //
    // The "Preset" selector changed. None -> uncompress; Max drivetime -> compress fully then sweep each
    // axis to its drive-time limit; Max total -> compress fully; anything >= 3 -> assert (invalid preset).
    // =============================================================================================
    void DeformationDebugComponent::OnCompressionPresetChange(void* /*lpValue*/, void* lpUserData)
    {
        DeformationDebugComponent* lpThis = static_cast<DeformationDebugComponent*>(lpUserData);

        if ( lpThis->mpSelectedRig == 0 )
        {
            return;
        }

        // ARTIST 0x826073C8..0x826073DC: a switch on the preset (cmplwi: an unsigned range test),
        // the default arm a streamed assert (DWARF lStrStream cpp:2009).
        switch ( lpThis->miCompressPreset )
        {
        case E_COMPRESS_NONE:
            lpThis->CompressSelectedRig( 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f );
            break;
        case E_COMPRESS_MAX_DRIVETIME:
            lpThis->CompressSelectedRig( 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f );
            lpThis->CompressSelectedRig_MaxDrivetime();
            break;
        case E_COMPRESS_MAX_TOTAL:
            lpThis->CompressSelectedRig( 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f );
            break;
        default:
            CGS_FAIL_STREAM_AT( "Invalid compression preset", KAC_DEFORMATION_DEBUG_COMPONENT_FILE, 2009 );
            break;
        }
    }
    // =============================================================================================
    // DetachPart  @ 0x825B97F8
    //
    // Flag the selected rig's "render car part" detach state. The X360 scans the rig's IK parts for the
    // one matching giDebugOnlyRenderThisCarPart (and fires the legacy "No longer works" assert if found),
    // then sets the rig's detach flag. The scan is a no-op tripwire; the meaningful effect is the flag.
    // =============================================================================================
    // DWARF (_compile/BrnPhysicsUnity2.cpp) locals: lpThis :2055, liRenderIndexToDetach :2057,
    // lpDeformationRig :2060, lHandlingBody :2066 (unused, no code), liPartIndex :2069, lpPart :2072.
    // ARTIST reads the render index before the rig (0x825B9814) and re-reads the rig through
    // lpThis for the final flag (0x825B9878).
    void DeformationDebugComponent::DetachPart(void* lpData)
    {
        DeformationDebugComponent* lpThis = static_cast<DeformationDebugComponent*>(lpData);
        const s32 liRenderIndexToDetach = giDebugOnlyRenderThisCarPart;
        DeformableObject* lpDeformationRig = lpThis->mpSelectedRig;
        if ( lpDeformationRig != 0 )
        {
            for ( s32 liPartIndex = 0; liPartIndex < lpDeformationRig->GetNumIKPartsDebug(); ++liPartIndex )
            {
                IKBodyPart* lpPart = &lpDeformationRig->GetIKPartDebug( liPartIndex );
                if ( lpPart->GetMeshId() == liRenderIndexToDetach )
                {
                    CGS_FAIL_AT( "No longer works", KAC_DEFORMATION_DEBUG_COMPONENT_FILE, 2075 );
                    break;
                }
            }

            lpThis->mpSelectedRig->SetDeformedThisFrameDebug();
        }
    }

    // X360 0x825B9708 / 0x825B9740.  The console stores a splat VecFloat; the PC physics
    // consumers use the equivalent scalar tuning value.
    void DeformationDebugComponent::JointPentrationMultiplierCallback(void* lpValue,
                                                                       void* /*lpUserData*/)
    {
        K_LIMIT_STRESS_MULTIPLIER = *static_cast<f32*>(lpValue);
    }

    void DeformationDebugComponent::JointForceMultiplierCallback(void* lpValue,
                                                                  void* /*lpUserData*/)
    {
        K_COLLISION_STRESS_MULTIPLIER = *static_cast<f32*>(lpValue);
    }

    // X360 0x825B9790.  Either of the two sliders republishes both values.
    void DeformationDebugComponent::AngularVelocityDetachmentCallback(void* /*lpValue*/,
                                                                      void* lpUserData)
    {
        DeformationDebugComponent* lpThis = static_cast<DeformationDebugComponent*>(lpUserData);
        KF_MAX_TOTAL_ANGULAR_VELOCITY_FOR_DETACHMENT = lpThis->mfAngularVelocityForDetachment;
        KF_ANGULAR_VELOCITY_DECAY = lpThis->mfAngularVelocityDecay;
    }

    // ARTIST registers the folded empty BaseCollisionGenerator::Destruct body for this action.
    void DeformationDebugComponent::ResetSensors(void* /*lpUserData*/)
    {
    }

    // DecFIGS names the console-inline action: schedule a complete deformation reset on the
    // selected model's next update.
    void DeformationDebugComponent::ResetSelectedRig(void* lpUserData)
    {
        DeformationDebugComponent* lpThis = static_cast<DeformationDebugComponent*>(lpUserData);
        if ( lpThis->mpSelectedRig != 0 )
        {
            lpThis->mpSelectedRig->ResetDeformationNextUpdate(true);
        }
    }

    // =============================================================================================
    // OnActivate  @ 0x82623198
    //
    // Register every editable with the debug menu. The X360 opens with a folded
    // BaseCollisionGenerator::Destruct(this) -- the trivial base prep the image folds onto one address;
    // it is a no-op here. The body then registers, in order:
    //   * the six compression sliders (step 0.025, range [0,1], read-only, OnCompressionChange);
    //   * the compression preset selector (None/Max drivetime/Max total, OnCompressionPresetChange);
    //   * the render-flag toggles + the "Selected rig" picker + the Slow-Mo flag;
    //   * the render-car-part selector + the three action buttons (Reset Sensors / Detach part / Reset
    //     selected rig) + the three master allow-flags;
    //   * the selected-sensor / selected-point pickers + their position sliders;
    //   * the impulse-scale + part-tuning + detachment-tuning globals.
    // Finally it re-selects rig 0 and sensor 0.
    // =============================================================================================
    void DeformationDebugComponent::OnActivate()
    {
        CgsDev::DebugComponent::OnActivate();   // 0x826231B0, an empty body folded at 0x8284CB38

        // ---- six compression sliders (PS3 :1464..:1498, one statement each) ------------------------
        RegisterVariable( &mfCompressFront, KPC_GROUP_COMPRESS, "Front" );
        RegisterVariable( &mfCompressRear, KPC_GROUP_COMPRESS, "Rear" );
        RegisterVariable( &mfCompressRightSide, KPC_GROUP_COMPRESS, "Right side" );
        RegisterVariable( &mfCompressLeftSide, KPC_GROUP_COMPRESS, "Left side" );
        RegisterVariable( &mfCompressFloor, KPC_GROUP_COMPRESS, "Floor" );
        RegisterVariable( &mfCompressRoof, KPC_GROUP_COMPRESS, "Roof" );

        static const f32 KF_COMPRESS_DELTA = 0.025f;   // DWARF :1471, 0x8209AE88
        SetStep( &mfCompressRightSide, KF_COMPRESS_DELTA );
        SetStep( &mfCompressLeftSide, KF_COMPRESS_DELTA );
        SetStep( &mfCompressFloor, KF_COMPRESS_DELTA );
        SetStep( &mfCompressRoof, KF_COMPRESS_DELTA );
        SetStep( &mfCompressRear, KF_COMPRESS_DELTA );
        SetStep( &mfCompressFront, KF_COMPRESS_DELTA );

        SetRange( &mfCompressRightSide, 0.0f, 1.0f );
        SetRange( &mfCompressLeftSide, 0.0f, 1.0f );
        SetRange( &mfCompressFloor, 0.0f, 1.0f );
        SetRange( &mfCompressRoof, 0.0f, 1.0f );
        SetRange( &mfCompressRear, 0.0f, 1.0f );
        SetRange( &mfCompressFront, 0.0f, 1.0f );

        SetReadOnly( &mfCompressRightSide, true );
        SetReadOnly( &mfCompressLeftSide, true );
        SetReadOnly( &mfCompressFloor, true );
        SetReadOnly( &mfCompressRoof, true );
        SetReadOnly( &mfCompressRear, true );
        SetReadOnly( &mfCompressFront, true );

        SetChangeCallback( &mfCompressRightSide, &OnCompressionChange, this );
        SetChangeCallback( &mfCompressLeftSide, &OnCompressionChange, this );
        SetChangeCallback( &mfCompressFloor, &OnCompressionChange, this );
        SetChangeCallback( &mfCompressRoof, &OnCompressionChange, this );
        SetChangeCallback( &mfCompressRear, &OnCompressionChange, this );
        SetChangeCallback( &mfCompressFront, &OnCompressionChange, this );

        // ---- compression preset selector -------------------------------------------------------
        maCompressPresetStrings[0].miValue = 0; maCompressPresetStrings[0].mpcName = "None";
        maCompressPresetStrings[1].miValue = 1; maCompressPresetStrings[1].mpcName = "Max drivetime";
        maCompressPresetStrings[2].miValue = 2; maCompressPresetStrings[2].mpcName = "Max total";
        RegisterVariable( &miCompressPreset, KPC_GROUP_COMPRESS, "Preset" );
        SetRange( &miCompressPreset, 0, KI_NUM_COMPRESS_PRESETS );
        SetOptions( &miCompressPreset, maCompressPresetStrings );
        SetChangeCallback( &miCompressPreset, &OnCompressionPresetChange, this );

        // ---- render-flag toggles + rig picker + slow-mo flag -----------------------------------
        RegisterVariable( &mbDrawDrivetimeLimitsBox, KPC_GROUP_COMPRESS, "Render drivetime limits" );
        RegisterVariable( &mbDrawDeformedBox,        KPC_GROUP_COMPRESS, "Render deformed box" );
        RegisterVariable( &mbDrawDetachedWheels,     KPC_GROUP_COMPRESS, "Render detached wheels" );
        RegisterVariable( &miSelectedRig, "Selected rig" );
        RegisterVariable( &kbSlowMoDeformation, "Slow-Mo Deformation" );

        RegisterVariable( &mbRenderDeformationRig,         KPC_GROUP_RENDER, "Render deformation rig" );
        RegisterVariable( &mbRenderTagPoints,              KPC_GROUP_RENDER, "Render tag points" );
        RegisterVariable( &mbRenderDrivenPoints,           KPC_GROUP_RENDER, "Render driven points" );
        RegisterVariable( &mbRenderOffsets,                KPC_GROUP_RENDER, "Render skinning offsets" );
        RegisterVariable( &mbRenderDrivenPointConnections, KPC_GROUP_RENDER, "Render driven point connections" );
        RegisterVariable( &giDebugOnlyRenderThisCarPart,   KPC_GROUP_RENDER, "Render car part" );

        RegisterFunction( &ResetSensors,     this, "Reset Sensors" );
        RegisterFunction( &DetachPart, this, "Detach part" );
        RegisterFunction( &ResetSelectedRig, this, "Reset selected rig" );

        RegisterVariable( &kbAllowDeformationDebug,     KPC_GROUP_FLAGS, "Allow deformation debug" );
        RegisterVariable( &kbAllowRandomPartDetachment, KPC_GROUP_FLAGS, "Allow random part Detachment" );
        RegisterVariable( &kbAllowDriveTimeDeformation, KPC_GROUP_FLAGS, "Allow Drive Time Deformation" );

        SetChangeCallback( &miSelectedRig, &OnSelectedRigChange, this );
        SetRange( &miSelectedRig, 0, KI_MAX_RIG_INDEX );

        // ---- selected sensor / point pickers ---------------------------------------------------
        RegisterVariable( &miSelectedSensor, KPC_GROUP_SENSORS, "Selected sensor" );
        SetChangeCallback( &miSelectedSensor, &OnSelectedSensorChange, this );
        SetRange( &miSelectedSensor, 0, KI_MAX_SENSOR_INDEX );

        RegisterVariable( &miSelectedPoint, KPC_GROUP_SENSORS, "Selected point" );
        SetChangeCallback( &miSelectedPoint, &OnSelectedPointChange, this );
        SetRange( &miSelectedPoint, 0, KI_MAX_POINT_INDEX );

        RegisterVariable( &mfSensorX,       KPC_GROUP_SENSORS, "Sensor X Pos" );
        RegisterVariable( &mfSensorY,       KPC_GROUP_SENSORS, "Sensor Y Pos" );
        RegisterVariable( &mfSensorZ,       KPC_GROUP_SENSORS, "Sensor Z Pos" );
        RegisterVariable( &mfSensorScratch, KPC_GROUP_SENSORS, "Sensor Scratch" );
        RegisterVariable( &mfPointX,        KPC_GROUP_SENSORS, "Point X Pos" );
        RegisterVariable( &mfPointY,        KPC_GROUP_SENSORS, "Point Y Pos" );
        RegisterVariable( &mfPointZ,        KPC_GROUP_SENSORS, "Point Z Pos" );

        SetStep( &mfPointX, 0.05f );
        SetStep( &mfPointY, 0.05f );
        SetStep( &mfPointZ, 0.05f );

        SetChangeCallback( &mfSensorX,       &OnSensorPositionChange, this );
        SetChangeCallback( &mfSensorY,       &OnSensorPositionChange, this );
        SetChangeCallback( &mfSensorZ,       &OnSensorPositionChange, this );
        SetChangeCallback( &mfSensorScratch, &OnSensorPositionChange, this );
        SetChangeCallback( &mfPointX,        &OnPointPositionChange, this );
        SetChangeCallback( &mfPointY,        &OnPointPositionChange, this );
        SetChangeCallback( &mfPointZ,        &OnPointPositionChange, this );

        SetStep( &mfSensorX,       0.1f );
        SetStep( &mfSensorY,       0.1f );
        SetStep( &mfSensorZ,       0.1f );
        SetStep( &mfSensorScratch, 0.1f );

        SetReadOnly( &miSelectedSensor, true );
        SetReadOnly( &mfSensorX,        true );
        SetReadOnly( &mfSensorY,        true );
        SetReadOnly( &mfSensorZ,        true );
        SetReadOnly( &mfSensorScratch,  true );

        // ---- impulse-scale + part + detachment tuning globals ----------------------------------
        RegisterVariable( &kfNormalImpulseScale, KPC_GROUP_IMPULSE, "Normal Impulse Scale" );
        SetRange( &kfNormalImpulseScale, 0.0f, 1.0f );
        SetStep( &kfNormalImpulseScale, 0.001f );
        RegisterVariable( &kfFrictionImpulseScale, KPC_GROUP_IMPULSE, "Friction Impulse Scale" );
        SetRange( &kfFrictionImpulseScale, 0.0f, 1.0f );
        SetStep( &kfFrictionImpulseScale, 0.001f );

        RegisterVariable( &kfPartLinearDrag, KPC_GROUP_PARTS, "Part linear drag" );
        SetStep( &kfPartLinearDrag, 0.001f );
        RegisterVariable( &kfPartAngularDrag, KPC_GROUP_PARTS, "Part angular drag" );
        SetStep( &kfPartAngularDrag, 0.001f );
        RegisterVariable( &kfPartMaxLinearVelocity, KPC_GROUP_PARTS, "Part max linear velocity" );
        SetStep( &kfPartMaxLinearVelocity, 0.1f );
        RegisterVariable( &kfPartMaxAngularVelocity, KPC_GROUP_PARTS, "Part max angular velocity" );
        SetStep( &kfPartMaxAngularVelocity, 0.1f );
        RegisterVariable( &kfPartMass, KPC_GROUP_PARTS, "Part mass" );
        SetStep( &kfPartMass, 0.1f );
        RegisterVariable( &kfPartInertiaMultiplier, KPC_GROUP_PARTS, "Part inertia multiplier" );
        SetStep( &kfPartInertiaMultiplier, 0.1f );
        RegisterVariable( &KF_PART_EXTRA_GRAVITY, KPC_GROUP_PARTS, "Part extra gravity" );
        SetStep( &KF_PART_EXTRA_GRAVITY, 0.1f );
        RegisterVariable( &KF_PART_DYNAMIC_FRICTION, KPC_GROUP_PARTS, "Part dynamic friction" );
        SetStep( &KF_PART_DYNAMIC_FRICTION, 0.1f );
        RegisterVariable( &KF_PART_STATIC_FRICTION, KPC_GROUP_PARTS, "Part static friction" );
        SetStep( &KF_PART_STATIC_FRICTION, 0.1f );

        mfAngularVelocityForDetachment = KF_MAX_TOTAL_ANGULAR_VELOCITY_FOR_DETACHMENT.GetFloat();
        mfAngularVelocityDecay         = KF_ANGULAR_VELOCITY_DECAY.GetFloat();
        RegisterVariable( &mfAngularVelocityForDetachment, KPC_GROUP_DETACH, "Angular velocity for detachment" );
        SetStep( &mfAngularVelocityForDetachment, 0.1f );
        RegisterVariable( &mfAngularVelocityDecay, KPC_GROUP_DETACH, "Angular velocity decay" );
        SetStep( &mfAngularVelocityDecay, 0.01f );

        RegisterVariable( &mfPenetrationLimitMultiplier, KPC_GROUP_DETACH, "Joint penetration multiplier" );
        SetStep( &mfPenetrationLimitMultiplier, 0.1f );
        mfPenetrationLimitMultiplier = K_LIMIT_STRESS_MULTIPLIER.GetFloat();
        RegisterVariable( &mfForceLimitMultiplier, KPC_GROUP_DETACH, "Joint force multiplier" );
        SetStep( &mfForceLimitMultiplier, 0.1f );
        mfForceLimitMultiplier = K_COLLISION_STRESS_MULTIPLIER.GetFloat();

        SetChangeCallback( &mfPenetrationLimitMultiplier, &JointPentrationMultiplierCallback, this );
        SetChangeCallback( &mfForceLimitMultiplier,       &JointForceMultiplierCallback, this );
        SetChangeCallback( &mfAngularVelocityForDetachment, &AngularVelocityDetachmentCallback, this );
        SetChangeCallback( &mfAngularVelocityDecay,         &AngularVelocityDetachmentCallback, this );

        // ---- initial selection -----------------------------------------------------------------
        miSelectedRig = 0;
        OnSelectedRigChange( &miSelectedRig, this );
        miSelectedSensor = 0;
        OnSelectedSensorChange( &miSelectedSensor, this );
    }

    // =============================================================================================
    // DrawDetachedWheels  @ 0x825DED20
    //
    // Draw a hollow sphere at each of the four wheels whose physics state has gone "detached" (Wheel::
    // mu8State == 2). For each wheel: resolve its streamed wheel spec (StreamedDeformationSpec::GetW), and
    // -- if the spec is mapped to a tag point (liTagPointIndex != -1) and the wheel position is finite --
    // transform the wheel position by the car's world transform and draw the marker.
    // =============================================================================================
    void DeformationDebugComponent::DrawDetachedWheels(CgsDev::Debug3DImmediateRender* lpRender)
    {
        CGS_ASSERT_AT( lpRender != 0, "lpDisplay != NULL", KAC_DEFORMATION_DEBUG_COMPONENT_FILE, 536);   // BrnDeformationDebugComponent.cpp:536

        DeformableObject* lpRig = mpSelectedRig;
        if ( lpRig == 0 )
        {
            return;
        }
        const StreamedDeformationSpec* lpSpec = lpRig->GetDeformationSpec();
        if ( lpSpec == 0 )
        {
            return;
        }
        BrnPhysics::Vehicle::VehiclePhysics* lpPhysics = lpRig->GetVehiclePhysicsDebug();
        if ( lpPhysics == 0 )
        {
            return;
        }

        const Matrix44Affine& lrXform = lpPhysics->GetTransform();

        for ( s32 liWheel = 0; liWheel < 4; ++liWheel )
        {
            const BrnPhysics::Vehicle::Wheel& lrWheel =
                // EVehicleDrivenWheel is a NAMESPACE-scope enum (BrnSimpleVehiclePhysics.h:52), not
                // nested in VehiclePhysics -- the nested copy retired with the re-parenting.
                lpPhysics->GetWheel( static_cast<BrnPhysics::Vehicle::EVehicleDrivenWheel>(liWheel) );
            CGS_ASSERT_AT( &lrWheel != 0, "lpWheel", KAC_DEFORMATION_DEBUG_COMPONENT_FILE, 556);   // BrnDeformationDebugComponent.cpp:556 (non-gating)

            const WheelSpec* lpWheelSpec = lpSpec->GetW( liWheel );
            CGS_ASSERT_AT( lpWheelSpec != 0, "lpWheelSpec", KAC_DEFORMATION_DEBUG_COMPONENT_FILE, 560);   // BrnDeformationDebugComponent.cpp:560

            if ( lpWheelSpec->liTagPointIndex == -1 )
            {
                continue;
            }

            // The wheels that have actually gone detached (mu8State == E_WHEEL_STATE_DETACHED, 2) always
            // get a marker. A still-attached wheel only warrants one once its mapped tag point has
            // displaced far enough from its rest position: the X360 (0x825DEE74-0x825DEEC0) reads the
            // rig's tag point at liTagPointIndex, forms (current pos - spec initial pos), and compares its
            // squared length (vmsum3fp128) against the tag spec's squared detach threshold
            // (mfDetachThresholdSquared, splatted) with a vcmpgtfp. -- NOT the wheel's body-point velocity,
            // and NOT against zero.
            if ( lrWheel.mu8State != 2 )
            {
                const TagPoint& lrTag = lpRig->GetTagPointDebug( lpWheelSpec->liTagPointIndex );
                const Vector3& lvCurrent  = lrTag.GetPosition();
                const Vector3  lvInitial  = lrTag.GetInitialPosition();
                const Vector3  lvDisplace = rw::math::vpu::Subtract( lvCurrent, lvInitial );
                const f32 lfDisplaceSq = rw::math::vpu::MagnitudeSquared( lvDisplace );
                if ( !( lfDisplaceSq > lrTag.GetDetachThresholdSquared() ) )
                {
                    continue;
                }
            }

            // The wheel position must be finite (the X360 vcmpeqfp. self-compare across xyz). Skip NaNs.
            const Vector3& lvWheelPos = lrWheel.mPosition;
            const bool lbFinite = rw::math::vpu::IsValid(lvWheelPos);
            CGS_ASSERT_AT( lbFinite, "Invalid wheel position: , please tell Graham D." , CGS_ARTIST_FILE_WHEEL_H, 412);   // Wheel.h:412

            const Vector3 lvWorld = TransformPointToWorld( lrXform, lvWheelPos );
            lpRender->DrawHollowSphere( lvWorld, KF_DEBUG_SPHERE_RADIUS, KRGBA_WHITE );
        }
    }

    namespace
    {
        // ---------------------------------------------------------------------------------------------
        // "Render only this car part" membership test (the X360 dword_82CDB49C filter, asm
        // 0x82606784-0x82606830 for tag points / 0x82606998-0x82606A44 for driven points).
        //
        // When a specific car part is selected (giDebugOnlyRenderThisCarPart != -1), each FLAT-array
        // tag/driven point is only drawn if it is owned by an IK part whose spec mesh-id matches the
        // selection. The console does this by ADDRESS IDENTITY: it walks every IK part whose
        // spec->GetMeshId() == selectedPart and, for each, scans the part's own point window comparing
        // the window element ADDRESS against the flat-array element address (the part windows point
        // INTO the rig's flat pools, so a window element and the matching flat element are the same
        // object). Reconstructed here with the same pointer-identity test via the named accessors.
        // ---------------------------------------------------------------------------------------------
        bool IsTagPointInSelectedPart(DeformableObject& lrRig, const TagPoint* lpFlatTag, s32 liSelectedPart)
        {
            const s32 liNumParts = lrRig.GetNumIKPartsDebug();
            for ( s32 liPart = 0; liPart < liNumParts; ++liPart )
            {
                IKBodyPart& lrPart = lrRig.GetIKPartDebug( liPart );
                if ( lrPart.GetSpec()->GetMeshId() != liSelectedPart )
                {
                    continue;
                }
                const s32 liWindow = lrPart.GetSpec()->GetNumberOfTagPoints();
                for ( s32 li = 0; li < liWindow; ++li )
                {
                    if ( lrPart.GetTagPoint( li ) == lpFlatTag )
                    {
                        return true;
                    }
                }
            }
            return false;
        }

        bool IsDrivenPointInSelectedPart(DeformableObject& lrRig, const IKDrivenPoint* lpFlatDriven,
                                         s32 liSelectedPart)
        {
            const s32 liNumParts = lrRig.GetNumIKPartsDebug();
            for ( s32 liPart = 0; liPart < liNumParts; ++liPart )
            {
                IKBodyPart& lrPart = lrRig.GetIKPartDebug( liPart );
                if ( lrPart.GetSpec()->GetMeshId() != liSelectedPart )
                {
                    continue;
                }
                const s32 liWindow = lrPart.GetSpec()->GetNumberOfDrivenPoints();
                for ( s32 li = 0; li < liWindow; ++li )
                {
                    if ( lrPart.GetDrivenPoint( li ) == lpFlatDriven )
                    {
                        return true;
                    }
                }
            }
            return false;
        }
    }

    // =============================================================================================
    // RenderWorld  @ 0x82606548
    //
    // Draw EVERY active deformation rig into the 3D debug renderer, gated by the per-feature render
    // flags. The X360 walks the manager's active-rig bit array (mModelsAdded, manager+75904) with a
    // next-set-bit scan; for each live rig it pulls the rig out of the model pool (manager+76032,
    // stride 26496 == GetDeformableObject) and -- if the rig's mbActive byte (rig+26402) is set --
    // renders, in order, off the rig's FLAT pools:
    //   * the rig's deformation sensors, ONCE per rig (gated by mbRenderDeformationRig);
    //   * the FLAT tag-point array (count rig+19216, base rig+15120, stride 32): a green marker
    //     triangle, a white highlight sphere on the selected point, and an optional dark-green
    //     skinning-offset line;
    //   * the FLAT driven-point array (count rig+25376, base rig+19232, stride 48): a red marker
    //     triangle, a white highlight sphere on the selected point, a white IK direction arrow, the
    //     dark-red driving-tag-point connection lines, and an optional skinning-offset line;
    //   * when a specific car part is selected (giDebugOnlyRenderThisCarPart != -1), a DrawAxis gizmo
    //     for each of that part's tag points that carries a deformation joint.
    // Finally, off mpSelectedRig only: the drive-time-limits box, the deformed box, and the detached
    // wheels.
    //
    // Each tag/driven point is filtered by the "render only this car part" selector (a pointer-identity
    // membership test against the selected part's point windows -- see the file-scope helpers above).
    // The selected-point highlight is gated on the mpSelectedRig POINTER (rig+20), not the int index.
    // =============================================================================================
    void DeformationDebugComponent::RenderWorld(CgsDev::Debug3DImmediateRender* lpRender)
    {
        CGS_ASSERT_AT( mpDeformationManager != 0, "mpDeformationManager != NULL", KAC_DEFORMATION_DEBUG_COMPONENT_FILE, 266);   // BrnDeformationDebugComponent.cpp:266

        const s32 liSelectedPart = giDebugOnlyRenderThisCarPart;   // -1 == all parts

        // Walk every live model slot via the manager's active-rig bit array (the asm's next-set-bit
        // scan over mModelsAdded). IsBitSet(i) is exactly the bit the scan tests, so
        // iterating 0..27 and skipping inactive slots reproduces the same rig set in index order.
        for ( s32 liRigIndex = 0; liRigIndex < 28; ++liRigIndex )
        {
            if ( mpDeformationManager == 0 || !mpDeformationManager->mModelsAdded.IsBitSet( liRigIndex ) )
            {
                continue;
            }

            DeformableObject* lpRig = &mpDeformationManager->mpaModels[liRigIndex];

            // The rig must be live (asm rig+26402 == mbActive) before any of its points draw.
            if ( !lpRig->IsActiveDebug() )
            {
                continue;
            }

            const Matrix44Affine& lrXform = lpRig->GetVehiclePhysicsDebug()->GetTransform();

            // ---- sensors (ONCE per rig, before the point loops) --------------------------------
            if ( mbRenderDeformationRig )
            {
                lpRig->RenderSensorsDebug( lpRender, miSelectedSensor );
            }

            // ---- tag points (FLAT array) -------------------------------------------------------
            if ( mbRenderTagPoints )
            {
                const s32 liNumTagPoints = lpRig->GetNumTagPointsDebug();
                CGS_ASSERT_AT( liNumTagPoints < 128, "liNumTagPoints < 128", KAC_DEFORMATION_DEBUG_COMPONENT_FILE, 295);   // BrnDeformationDebugComponent.cpp:295
                for ( s32 liTag = 0; liTag < liNumTagPoints; ++liTag )
                {
                    TagPoint& lrTag = lpRig->GetTagPointDebug( liTag );

                    // Filter by the selected car part (pointer-identity membership; -1 == draw all).
                    if ( liSelectedPart != -1 && !IsTagPointInSelectedPart( *lpRig, &lrTag, liSelectedPart ) )
                    {
                        continue;
                    }

                    const Vector3 lvWorld = TransformPointToWorld( lrXform, lrTag.GetPosition() );

                    // Highlight the selected tag point (gate on the mpSelectedRig POINTER, rig+20).
                    if ( mpSelectedRig != 0 && miSelectedPoint == liTag )
                    {
                        lpRender->DrawHollowSphere( lvWorld, KF_DEBUG_SPHERE_RADIUS, KRGBA_WHITE );
                    }

                    // A small marker triangle at each tag point (green). The X360 corners are
                    // A=lvWorld, B=lvWorld+{0,+r,0}, C=lvWorld+{0,0,+r} (in that order).
                    const Vector3 lvB(__vaddfp(lvWorld.mV, XMVectorSet(0.0f, KF_DEBUG_TRIANGLE_RADIUS, 0.0f, 0.0f)));
                    const Vector3 lvC(__vaddfp(lvWorld.mV, XMVectorSet(0.0f, 0.0f, KF_DEBUG_TRIANGLE_RADIUS, 0.0f)));
                    lpRender->DrawHollowTriangle( lvWorld, lvB, lvC, KRGBA_GREEN );

                    // The skinning offset (tag world pos -> rotated initial-position offset), drawn as
                    // a line. lvWorld - rotate(pos - init) == transform(init), so draw to the
                    // world-space initial position.
                    if ( mbRenderOffsets )
                    {
                        const Vector3 lvInit = TransformPointToWorld( lrXform, lrTag.GetInitialPosition() );
                        lpRender->DrawLine( lvWorld, lvInit, KRGBA_OFFSET );
                    }
                }
            }

            // ---- driven points (FLAT array) ----------------------------------------------------
            if ( mbRenderDrivenPoints )
            {
                const s32 liNumDrivenPoints = lpRig->GetNumDrivenPointsDebug();
                CGS_ASSERT_AT( liNumDrivenPoints < 128, "liNumDrivenPoints < 128", KAC_DEFORMATION_DEBUG_COMPONENT_FILE, 362);   // BrnDeformationDebugComponent.cpp:362
                // The highlight index subtracts the SELECTED rig's tag-point count (asm reads
                // *(mpSelectedRig+19216), not the iterated rig's), so cache it once when a rig is
                // selected. Left at 0 when there is no selection (the highlight gate is off anyway).
                const s32 liSelectedRigTagPoints = ( mpSelectedRig != 0 )
                                                       ? mpSelectedRig->GetNumTagPointsDebug() : 0;
                for ( s32 liDriven = 0; liDriven < liNumDrivenPoints; ++liDriven )
                {
                    IKDrivenPoint& lrDriven = lpRig->GetDrivenPointDebug( liDriven );

                    if ( liSelectedPart != -1 && !IsDrivenPointInSelectedPart( *lpRig, &lrDriven, liSelectedPart ) )
                    {
                        continue;
                    }

                    const Vector3 lvWorld = TransformPointToWorld( lrXform, lrDriven.GetPosition() );

                    // Highlight the selected driven point (gate on mpSelectedRig; the global point index
                    // minus the SELECTED rig's tag-point count selects into the driven-point array).
                    if ( mpSelectedRig != 0 && miSelectedPoint - liSelectedRigTagPoints == liDriven )
                    {
                        lpRender->DrawHollowSphere( lvWorld, KF_DEBUG_SPHERE_RADIUS, KRGBA_WHITE );
                    }

                    const Vector3 lvB(__vaddfp(lvWorld.mV, XMVectorSet(0.0f, KF_DEBUG_TRIANGLE_RADIUS, 0.0f, 0.0f)));
                    const Vector3 lvC(__vaddfp(lvWorld.mV, XMVectorSet(0.0f, 0.0f, KF_DEBUG_TRIANGLE_RADIUS, 0.0f)));
                    lpRender->DrawHollowTriangle( lvWorld, lvB, lvC, KRGBA_RED );

                    // The IK direction arrow: from the driven point to (point + rotated constraint
                    // direction). The X360 splats the driven point's direction lane (mDirection,
                    // driven+16) and rotates it by the car transform (no translation).
                    const Vector3 lvArrowTip = TransformDirectionToWorld( lrXform, lrDriven.GetDirection() );
                    const Vector3 lvArrowEnd(__vaddfp(lvWorld.mV, lvArrowTip.mV));
                    lpRender->DrawArrow( lvWorld, lvArrowEnd, KRGBA_WHITE );

                    // The two connection lines to the driven point's driving tag points (A and B): each
                    // tag-point world position joined to the driven point.
                    if ( mbRenderDrivenPointConnections )
                    {
                        const TagPoint* lpTagA = lrDriven.GetTagPointA();
                        const TagPoint* lpTagB = lrDriven.GetTagPointB();
                        const Vector3 lvWorldA = TransformPointToWorld( lrXform, lpTagA->GetPosition() );
                        lpRender->DrawLine( lvWorld, lvWorldA, KRGBA_CONNECTION );
                        const Vector3 lvWorldB = TransformPointToWorld( lrXform, lpTagB->GetPosition() );
                        lpRender->DrawLine( lvWorld, lvWorldB, KRGBA_CONNECTION );
                    }

                    // The driven point's skinning offset (to its world-space original position).
                    if ( mbRenderOffsets )
                    {
                        const Vector3 lvOrig = TransformPointToWorld( lrXform, lrDriven.GetOriginalPosition() );
                        lpRender->DrawLine( lvWorld, lvOrig, KRGBA_OFFSET );
                    }
                }
            }

            // ---- per-joint axis gizmos for the selected car part -------------------------------
            // When a specific part is selected, draw a coordinate-axis gizmo at each of that part's
            // tag points that carries a deformation joint (asm 0x82606BF4-0x82606E24). The gizmo basis
            // is the joint's (defaultDirection, axis, axis x defaultDirection) frame, orthonormalised
            // then rotated by the car transform, anchored at the joint's transformed position.
            if ( liSelectedPart != -1 )
            {
                const s32 liNumParts = lpRig->GetNumIKPartsDebug();
                for ( s32 liPart = 0; liPart < liNumParts; ++liPart )
                {
                    IKBodyPart& lrPart = lpRig->GetIKPartDebug( liPart );
                    const IKBodyPartSpec* lpPartSpec = lrPart.GetSpec();
                    if ( lpPartSpec->GetMeshId() != liSelectedPart )
                    {
                        continue;
                    }

                    const s32 liNumPartTags = lpPartSpec->GetNumberOfTagPoints();
                    for ( s32 liTag = 0; liTag < liNumPartTags; ++liTag )
                    {
                        const TagPoint* lpTag = lrPart.GetTagPoint( liTag );
                        if ( !lpTag->HasJoint() )
                        {
                            continue;
                        }

                        const DeformationJointSpec* lpJoint = lpPartSpec->GetJointSpec( lpTag->GetJointIndex() );

                        // Build the joint's local basis: rows = (defaultDirection, axis,
                        // axis x defaultDirection), then orthonormalise (the X360 cross + OrthoNormalize3x3).
                        Matrix44Affine lLocalBasis;
                        lLocalBasis.xAxis = lpJoint->mJointDefaultDirection;
                        lLocalBasis.yAxis = lpJoint->mJointAxis;
                        lLocalBasis.zAxis = rw::math::vpu::Cross( lpJoint->mJointAxis, lpJoint->mJointDefaultDirection );
                        lLocalBasis.wAxis = lpJoint->mJointPosition;
                        const Matrix44Affine lOrtho = rw::math::vpu::OrthoNormalize3x3( lLocalBasis );

                        // Rotate each orthonormal axis by the car transform and place the gizmo at the
                        // transformed joint position.
                        Matrix44Affine lWorld;
                        lWorld.xAxis = TransformDirectionToWorld( lrXform, lOrtho.xAxis );
                        lWorld.yAxis = TransformDirectionToWorld( lrXform, lOrtho.yAxis );
                        lWorld.zAxis = TransformDirectionToWorld( lrXform, lOrtho.zAxis );
                        lWorld.wAxis = TransformPointToWorld( lrXform, lpJoint->mJointPosition );
                        lpRender->DrawAxis( lWorld, KRGBA_WHITE );
                    }
                }
            }
        }

        // ---- drive-time-limits box (mpSelectedRig only) ------------------------------------------
        if ( mbDrawDrivetimeLimitsBox && mpSelectedRig != 0 )
        {
            const Matrix44Affine& lrXform = mpSelectedRig->GetVehiclePhysicsDebug()->GetTransform();
            lpRender->DrawBox( mpSelectedRig->GetDriveTimeLimitsMin(), mpSelectedRig->GetDriveTimeLimitsMax(),
                               lrXform, KRGBA_WHITE );
        }

        // ---- deformed box (mpSelectedRig only) ---------------------------------------------------
        if ( mbDrawDeformedBox && mpSelectedRig != 0 )
        {
            const Matrix44Affine& lrXform = mpSelectedRig->GetVehiclePhysicsDebug()->GetTransform();
            CgsGeometric::AxisAlignedBox lBox;
            mpSelectedRig->GetDeformedBoundingBox( &lBox );
            const Vector3 lvMin = lBox.mMin;
            const Vector3 lvMax = lBox.mMax;
            lpRender->DrawBox( lvMin, lvMax, lrXform, KRGBA_BLUE );
        }

        // ---- detached wheels (uses mpSelectedRig internally) -------------------------------------
        if ( mbDrawDetachedWheels )
        {
            DrawDetachedWheels( lpRender );
        }
    }
}
}

// FOLDED FROM BrnDeformationDebugComponent_Construct.cpp
#include "GameSource/Physics/DeformationManager/BrnDeformationDebugComponent.h"
#include "GameSource/Physics/DeformationManager/BrnDeformationManager.h"                          // DeformationManager
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h"         // DeformableObject + debug accessors
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPartPool.h"       // KF_PART_EXTRA_GRAVITY (DWARF h:34)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformationSensor.h"        // DeformationSensor
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h"  // StreamedDeformationSpec
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"                                // CgsGeometric::Sphere
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                                       // CGS_ASSERT + ARTIST location

// ==================================================================================================
// The DeformationDebugComponent::Construct chain -- SPLIT OUT of BrnDeformationDebugComponent.cpp.
// BUILD-MECHANICS SPLIT ONLY: every body below was MOVED verbatim. PhysicsModule::Construct reaches
// it through DeformationManager::Construct, whose first act is to construct this component.
//
// The two out-of-line accessors come along because OnSelectedSensorChange calls both and this file
// was their only home.
//
// BrnDeformationDebugComponent.cpp is mounted as well, so re-merging is a plain move of these bodies.
// ==================================================================================================

namespace BrnPhysics
{
namespace Deformation
{
    // Set by OnSelectedRigChange; defined by the deformation-physics TUs (see the extern block in
    // BrnDeformationDebugComponent.cpp).
    extern bool kbAllowDeformationDebug;

    // The manager's model-slot accessor (declared-only in BrnDeformationManager.h, which keeps
    // DeformableObject forward-declared). &mpaModels[liIndex] from the pool base. The component itself
    // indexes mpaModels directly (OnSelectedRigChange, RenderWorld); the callers outside it use this.
    DeformableObject* DeformationManager::GetDeformableObject(s32 liIndex)
    {
        return &mpaModels[liIndex];
    }

    // =============================================================================================
    // Construct  @ 0x82606480
    //
    // Two-phase init: base DebugComponent::Construct (the folded BaseCollisionGenerator::Destruct),
    // assert + cache the manager, zero every slider/selector/flag, then refresh the selected rig.
    // =============================================================================================
    void DeformationDebugComponent::Construct(DeformationManager* lpDeformationManager)
    {
        // ARTIST 0x8260649C: the base two-phase init, an empty body (PS3 DecFIGS
        // CgsDev::DebugComponent::Construct is `;`) folded at 0x8284CB38.
        CgsDev::DebugComponent::Construct();

        CGS_ASSERT_AT(lpDeformationManager != 0, "lpDeformationManager != NULL",
            KAC_DEFORMATION_DEBUG_COMPONENT_FILE, 158 /* ARTIST 0x826064B0 */);
        mpDeformationManager = lpDeformationManager;

        mfCompressRightSide = 0.0f;
        mfCompressLeftSide  = 0.0f;
        mfCompressFloor     = 0.0f;
        mfCompressRoof      = 0.0f;
        mfCompressRear      = 0.0f;
        mfCompressFront     = 0.0f;

        mbRenderDeformationRig          = false;
        mbRenderTagPoints               = false;
        mbRenderDrivenPoints            = false;
        mbRenderOffsets                 = false;
        mbRenderDrivenPointConnections  = false;

        miSelectedSensor   = 0;
        mpSelectedSensor   = 0;
        miSelectedRig      = 0;
        mpSelectedRig      = 0;
        miCompressPreset   = 0;

        mbDrawDrivetimeLimitsBox = false;
        mbDrawDeformedBox        = false;
        mbDrawDetachedWheels     = false;

        OnSelectedRigChange( &miSelectedRig, this );
    }


    // =============================================================================================
    // OnSelectedRigChange  @ 0x825DF408  (registered VariableCallbackFunction; static)
    //
    // The "Selected rig" slider changed. Validate the index against the active-rigs bit array, then:
    //  - if that rig is live: bind mpSelectedRig to it, enable the compression sliders, flip the global
    //    deformation-debug allow flag, and refresh the selected sensor;
    //  - otherwise: clear mpSelectedRig + the sensor/point selection and make every editable read-only.
    // =============================================================================================
    void DeformationDebugComponent::OnSelectedRigChange(void* /*lpValue*/, void* lpUserData)
    {
        // DWARF (_compile/BrnPhysicsUnity2.cpp) lists only lpThis (cpp:2126): every field is re-read
        // through it, as ARTIST re-loads the manager and the index (0x825DF518 / 0x825DF524) after
        // the inlined IsBitSet's assert. ARTIST 0x825DF408 tests the rig bit with no null test of the
        // manager; the only assert is IsBitSet's own bound (CgsBitArray.h:203, nested containers path).
        DeformationDebugComponent* lpThis = static_cast<DeformationDebugComponent*>(lpUserData);

        if ( lpThis->mpDeformationManager->mModelsAdded.IsBitSet( lpThis->miSelectedRig ) )
        {
            lpThis->mpSelectedRig = &lpThis->mpDeformationManager->mpaModels[lpThis->miSelectedRig];

            lpThis->SetReadOnly( &lpThis->mfCompressRightSide, false );
            lpThis->SetReadOnly( &lpThis->mfCompressLeftSide,  false );
            lpThis->SetReadOnly( &lpThis->mfCompressFloor,     false );
            lpThis->SetReadOnly( &lpThis->mfCompressRoof,      false );
            lpThis->SetReadOnly( &lpThis->mfCompressRear,      false );
            lpThis->SetReadOnly( &lpThis->mfCompressFront,     false );

            kbAllowDeformationDebug = true;
            OnSelectedSensorChange( &lpThis->miSelectedSensor, lpThis );
        }
        else
        {
            lpThis->mpSelectedRig    = 0;
            lpThis->mpSelectedSensor = 0;
            lpThis->miSelectedSensor = 0;

            lpThis->SetReadOnly( &lpThis->miSelectedSensor, true );
            lpThis->SetReadOnly( &lpThis->mfSensorX,        true );
            lpThis->SetReadOnly( &lpThis->mfSensorX,        true );
            lpThis->SetReadOnly( &lpThis->mfSensorY,        true );
            lpThis->SetReadOnly( &lpThis->mfSensorZ,        true );
            lpThis->SetReadOnly( &lpThis->mfSensorScratch,  true );
            lpThis->SetReadOnly( &lpThis->mfCompressRightSide, true );
            lpThis->SetReadOnly( &lpThis->mfCompressLeftSide,  true );
            lpThis->SetReadOnly( &lpThis->mfCompressFloor,     true );
            lpThis->SetReadOnly( &lpThis->mfCompressRoof,      true );
            lpThis->SetReadOnly( &lpThis->mfCompressRear,      true );
            lpThis->SetReadOnly( &lpThis->mfCompressFront,     true );
        }
    }


    // =============================================================================================
    // OnSelectedSensorChange  @ 0x825DF310  (registered VariableCallbackFunction; static)
    //
    // The "Selected sensor" slider changed. If a rig is selected and the index is in range, bind the
    // selected sensor, copy its local-sphere centre + scratch amount into the X/Y/Z/scratch sliders, and
    // make those four editable.
    // =============================================================================================
    void DeformationDebugComponent::OnSelectedSensorChange(void* /*lpValue*/, void* lpUserData)
    {
        DeformationDebugComponent* lpThis = static_cast<DeformationDebugComponent*>(lpUserData);

        DeformableObject* lpRig = lpThis->mpSelectedRig;
        if ( lpRig == 0 )
        {
            return;
        }

        const s32 liSensor = lpThis->miSelectedSensor;
        if ( liSensor >= lpRig->GetDeformationSpec()->GetNumDeformationSensors() )
        {
            return;
        }

        // ARTIST825DF344..350 forms rig+432*(index+15): 432*15 is the
        // maDeformationSensors base0x1950, already represented by the named accessor.
        DeformationSensor& lrSensor = lpRig->GetSensorDebug( liSensor );
        lpThis->mpSelectedSensor = &lrSensor;

        // ARTIST 0x825DF36C..0x825DF3B0 re-reads the sphere pointer for each lane, copies the
        // centre by value (Sphere::GetPosition, DWARF CgsSphere.h:37, header-inline: lvx) and reads
        // the lane through VecFloatRef<axis>::operator float.
        lpThis->mfSensorX       = lrSensor.GetLocalSpaceSphere()->GetPosition().GetX();
        lpThis->mfSensorY       = lrSensor.GetLocalSpaceSphere()->GetPosition().GetY();
        lpThis->mfSensorZ       = lrSensor.GetLocalSpaceSphere()->GetPosition().GetZ();
        lpThis->mfSensorScratch = lrSensor.GetScratchAmount();

        lpThis->SetReadOnly( &lpThis->miSelectedSensor, false );
        lpThis->SetReadOnly( &lpThis->mfSensorX,        false );
        lpThis->SetReadOnly( &lpThis->mfSensorY,        false );
        lpThis->SetReadOnly( &lpThis->mfSensorZ,        false );
        lpThis->SetReadOnly( &lpThis->mfSensorScratch,  false );
    }

}
}

#undef CGS_ARTIST_FILE_WHEEL_H
