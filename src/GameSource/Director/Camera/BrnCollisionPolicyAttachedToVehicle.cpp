// ============================================================================
// GameSource/Director/Camera/BrnCollisionPolicyAttachedToVehicle.cpp
//
// Compilation home for the BrnDirector::Camera::CollisionPolicyAttachedToVehicle bodies (DWARF
// CollisionPolicies/BrnCollisionPolicyAttachedToVehicle.cpp):
//   - CollisionPolicyAttachedToVehicle::SetDesiredHeight          @0x821F3950
//   - CollisionPolicyAttachedToVehicle::GenerateSceneQueries      @0x82252690   (2026-09-28, pieces 7b / 6a)
//   - CollisionPolicyAttachedToVehicle::ProcessSceneQueryResults  @0x82252888   (2026-09-28, pieces 7b / 6a)
//   - CollisionPolicyAttachedToVehicle::ResolveCollisions         @0x82224948   (2026-09-28, pieces 7b / 6a)
//   - CollisionPolicyAttachedToVehicle::UpdateRadius              @0x8220E4D0   (2026-09-28, piece 7b)
//   - CollisionPolicyAttachedToVehicle::UpdateMinElevation        @0x822405B8   (2026-09-28, piece 7b)
// and of the FrustrumCollisionResolver the policy embeds (DWARF BrnCollisionPolicy.cpp; on this build the collision
// policy family is split by class, and the resolver rides with its only embedder):
//   - FrustrumCollisionResolver::GenerateSceneQueries             @0x82252540   (2026-09-28, piece 6a)
//   - FrustrumCollisionResolver::CalculateFrustumLineTests        @0x8220DDE8   (2026-09-28, piece 6a)
//   - FrustrumCollisionResolver::RequestFrustumLineTests          @0x8223FD70   (2026-09-28, piece 6a)
//   - FrustrumCollisionResolver::ProcessSceneQueryResults         @0x822242F8   (2026-09-28, piece 6a)
//   - FrustrumCollisionResolver::ResolveVehicleCollisions         @0x82223890   (2026-09-28, piece 6b)
//   - FrustrumCollisionResolver::ResolveVehicleCollision          @0x8220DBC8   (2026-09-28, piece 6b)
//   - FrustrumCollisionResolver::GetHeightAboveTraffic            @0x821F9098   (2026-09-28, piece 6b)
// Both Constructs (@0x82224890, the resolver's inlined in it) are inline in BrnCollisionPolicy.h.
//
// The policy of every camera that hangs off a car (the chase cam BehaviourGameplayExternal -- which is also the
// crash state's fallback camera, SharedCameraContainer::mGameplayExternal -- the gyro cam, the ICE-anim car-relative
// takes, and the aftertouch / deathcam / loose-attachment / orbit cameras). Per frame, through the director's
// scene-query pass (MainDirector::UpdateCameraBehavioursPreScene / PostScene):
//   GenerateSceneQueries      lift the camera to the minimum elevation above the car and ask the ground constraint;
//                             then EITHER post one nearest line test from the car to the camera (the plain arm:
//                             flags 2 world only, or 0x1E world + entities, excluding the car and its parts) OR -- the
//                             cameras that set mbUseFrustrumResolver -- ease the traffic resolution and hand over to
//                             the resolver, which lifts the camera over the cars around it (the chase cam only:
//                             mbDoVehicleCollision), gives the camera its near clip and posts FOUR world-only nearest
//                             line tests along the edges of the view frustum, from beside the car to past the corners
//                             of the near plane;
//   ProcessSceneQueryResults  pull the camera in front of what they hit (ResolveCollisions: 1 m in front of the plain
//                             arm's hit, or out of each frustum corner's hit), then raise the minimum elevation when
//                             the camera was pulled in (UpdateMinElevation) and ease the radius back out
//                             (UpdateRadius).
// ============================================================================

#include "GameSource/Director/Camera/BrnCollisionPolicy.h"
#include "GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h"   // CgsEllipsoid.h, then trianglequery.h: ARTIST 0x82CD0158..0x82CD0160, ahead of the two constants below
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"                // CgsCore::KVF_HALF_PI (0x830180F0)
#include "SDKs/EATech/include/rw/math/vpu/trig.h"                       // rw::math::vpu::Cos
#include "GameSource/Director/Camera/Camera.h"                         // Camera::mTransform (the eye), the near clip
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"         // VehicleInfo::mRaceCarState (transform, entity)
#include "GameSource/Director/Utils/BrnDirectorAllVehicleData.h"       // what VehicleRef::Get resolves against
#include "GameSource/Director/Utils/BrnSceneQueryInterface.h"          // SceneQueryInterface::LineTestNearest
#include "GameSource/Director/Camera/Utils/CameraUtils.h"              // Get/ApplyPitchAboutPointRads, ResolveLineTest...
#include "GameSource/Director/Camera/Utils/BrnConsoleVpu.h"            // the VMX roundings (Dot3 / fused lanes / Divide)
#include "SDKs/XboxMath/XMVectorTan.h"                                 // XMVectorTan @0x821F0788 (the half field of view)
#include "SDKs/XboxMath/XMVectorCos.h"                                 // XMVectorCos @0x821F06B0 (the roof over a car)
#include "SDKs/XboxMath/XMVectorATan.h"                                // XMVectorATan @0x821F0A70 (the push-out's pitch)
#include "SDKs/XboxMath/XMVectorSinCos.h"                              // the X rotation's sine / cosine, inlined
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficDirectorInterfaces.h"  // the traffic

#include <cmath>

namespace BrnDirector
{
namespace Camera
{

namespace
{
    // The literals the bodies load, read from the image.
    // KF_DEGREES_TO_RADIANS: rwmath's DEGREES_TO_RADIANS (fpu/constants.h:56; the unity's copy 0x82001744)
                                                          //   CalculateFrustumLineTests 0x8220DE44,
                                                          //   the resolver's ProcessSceneQueryResults 0x822243D0
    // KF_RADIANS_TO_DEGREES: rwmath's RADIANS_TO_DEGREES (fpu/constants.h:59; the unity's copy 0x82001748)
                                                          //                             UpdateMinElevation 0x822405EC
                                                          //   CalculateFrustumLineTests 0x8220DED8,
                                                          //   the resolver's ProcessSceneQueryResults 0x822243AC
                                                          //   the resolver's ProcessSceneQueryResults 0x8222439C

    // The splats the VMX bodies build in registers (no load): 0.5 and 1 are vcfsx / vcsxwfp128 of vspltisw 1 scaled
    // by 2^-1 / 2^0 (ProcessSceneQueryResults 0x82252920 / 0x82252928, CalculateFrustumLineTests 0x8220DE24 /
    // 0x8220DEA4, RequestFrustumLineTests 0x8223FDAC / 0x8223FDB4, the resolver's ProcessSceneQueryResults
    // 0x82224398), 2 is vcfsx(vspltisw 2, 0) (CalculateFrustumLineTests 0x8220DE18).

    // The four frustum line tests' entity types: world only (`li r5, 2` before each of the four calls).
    const u32 KU_FRUSTUM_TEST_ENTITY_TYPES = 2u;

    // rw::math's splat of pi / 2: the .bss VecFloat 0x830180F0 its CRT thunk 0x82C6D200 fills from the .data float
    // 0x82F3192C == 0x3FC90FDB (GetHeightAboveTraffic 0x821F90E4).
    // KF_HALF_PI: rwmath's HALF_PI (fpu/constants.h:71; the unity's copy 0x82001754)


    // rw::math::vpu::Matrix44AffineFromXRotationAngle as ResolveVehicleCollisions inlines it (0x82223ECC..
    // 0x822240AC): the XMVectorSinCos inline (SDKs/XboxMath/XMVectorSinCos.h -- the same tables, the same powers
    // and terms), then the rows packed by the vperm control 0x82CDA350 (lanes a.x, b.y, a.x, a.x) and vrlimi128 into
    // z:  xAxis {1, 0, 0, 1}  yAxis {0, cos, sin, 0}  zAxis {0, -sin, cos, 0}  wAxis 0   (-sin: a vxor of the sign).
    // xAxis.w is the 1 the vperm leaves there; the product below never reads a rotation row's w.
    rw::math::vpu::Matrix44Affine XRotation(f32 lfAngle)
    {
        f32 lfSin = 0.0f;
        f32 lfCos = 0.0f;
        XboxMath::XMVectorSinCos(&lfSin, &lfCos, lfAngle);
        rw::math::vpu::Matrix44Affine lRotation;
        lRotation.xAxis.mV.x = 1.0f;  lRotation.xAxis.mV.y = 0.0f;    lRotation.xAxis.mV.z = 0.0f;   lRotation.xAxis.mV.w = 1.0f;
        lRotation.yAxis.mV.x = 0.0f;  lRotation.yAxis.mV.y = lfCos;   lRotation.yAxis.mV.z = lfSin;  lRotation.yAxis.mV.w = 0.0f;
        lRotation.zAxis.mV.x = 0.0f;  lRotation.zAxis.mV.y = -lfSin;  lRotation.zAxis.mV.z = lfCos;  lRotation.zAxis.mV.w = 0.0f;
        lRotation.wAxis.mV.x = 0.0f;  lRotation.wAxis.mV.y = 0.0f;    lRotation.wAxis.mV.z = 0.0f;   lRotation.wAxis.mV.w = 0.0f;
        return lRotation;
    }
}

// ----------------------------------------------------------------------------
// The FrustrumCollisionResolver tunables (DWARF BrnCollisionPolicy.h:157..:172). Each VecFloat is a .bss splat a CRT
// thunk fills at start-up -- `lfs f0, <rodata> ; stfs ; lvlx ; vspltw 0 ; stvx128` -- so it is the splat of that
// float, read from the image (the .bss slot <- its thunk, the float):
// BrnCollisionPolicy.h:209 and :156, the two before them in ARTIST's table (slots 0x82CD0164, 0x82CD0168): each is the splat of a
// float read from its own cell (`lvlx` of the object, not an immediate) -- KF_LOOKAHEAD_TIME_FLOAT, the .rdata cell
// 0x82001B6C == 1.0f defined in BrnGeometryCollisionPredictor.cpp, and Camera::KF_DEFAULT_NEAR_CLIP_DISTANCE, the .data cell
// 0x82CDA560 == 0.15f defined in Camera.cpp (DWARF's kfNearClipDistance, BrnCollisionPolicy.h:164, has no ARTIST address yet).
const VecFloat GeometryCollisionPredictor::KF_LOOKAHEAD_TIME_VECFLOAT(GeometryCollisionPredictor::KF_LOOKAHEAD_TIME_FLOAT);  // 0x82FAA9A0 <- 0x82C49170
VecFloat FrustrumCollisionResolver::sDefaultDesiredNearClip(Camera::KF_DEFAULT_NEAR_CLIP_DISTANCE);                        // 0x82FAA790 <- 0x82C49190
VecFloat FrustrumCollisionResolver::sMaxViewportHalfWidth(0.6f);       // 0x82FAA7B0 <- 0x82C491B0, flt_82004D00 0x3F19999A
VecFloat FrustrumCollisionResolver::sMaxViewportHalfHeight(0.5f);      // 0x82FAAAB0 <- 0x82C491D8, flt_82001DA0 0x3F000000
VecFloat FrustrumCollisionResolver::sTestStartWidthPadding(0.1f);      // 0x82FAAB50 <- 0x82C49200, flt_82004014 0x3DCCCCCD
VecFloat FrustrumCollisionResolver::sTestLengthPadding(1.0f);          // 0x82FAA910 <- 0x82C49228, flt_82001C98 0x3F800000
VecFloat FrustrumCollisionResolver::kvfHorizontalExtentsScale(1.0f);           // 0x82FAA9B0 <- 0x82C49250, flt_82001C98 0x3F800000
VecFloat FrustrumCollisionResolver::kvfVehicleCollisionCurveTopScale(2.5f);    // 0x82FAAA90 <- 0x82C49278, flt_82005548 0x40200000
VecFloat FrustrumCollisionResolver::kvfVehicleCollisionCurveBottomScale(2.0f); // 0x82FAA970 <- 0x82C492A0, flt_82001D9C 0x40000000
VecFloat FrustrumCollisionResolver::kvfVehicleCollisionReturnSpeed(0.01f);     // 0x82FAAB30 <- 0x82C492C8, flt_82002138 0x3C23D70A
VecFloat FrustrumCollisionResolver::kvfDistBelowCarToIgnoreCollision(0.5f);    // 0x82FAA980 <- 0x82C492F0, flt_82001DA0 0x3F000000
VecFloat FrustrumCollisionResolver::kvfMinVehicleResolveAmount(0.01f); // 0x82FAA700 <- 0x82C49318, flt_82002138 0x3C23D70A
// A .data float, read where it is used (CalculateFrustumLineTests 0x8220DE28, ProcessSceneQueryResults 0x8222438C).
f32      FrustrumCollisionResolver::kfFOVBodgeAmount = 2.0f;            // flt_82CDA6E0 == 0x40000000

// DWARF BrnCollisionPolicy.cpp:161 `const VecFloat KVF_MIN_CAMERA_DIST` (namespace BrnDirector::Camera): the floor
// under the camera-to-target distance ResolveVehicleCollisions divides by. The .bss splat 0x82FAA720, filled by the
// CRT thunk 0x82C49340 -- the one after kvfMinVehicleResolveAmount's, in definition order -- from flt_82002540 ==
// 0x38D1B717.
const VecFloat KVF_MIN_CAMERA_DIST(1.0e-4f);

// The policy's traffic ramp (DWARF BrnCollisionPolicyAttachedToVehicle.cpp:27..:29), folded into literals by the
// console's compiler (GenerateSceneQueries 0x822527C8 / 0x822527E4 / 0x822527F8):
const f32 CollisionPolicyAttachedToVehicle::kfSpeedLimitForTrafficCollision = 35.0f;  // flt_82009D58 == 0x420C0000
const f32 CollisionPolicyAttachedToVehicle::kfTrafficCollisionRampUp        = 0.05f;  // flt_820047C8 == 0x3D4CCCCD
const f32 CollisionPolicyAttachedToVehicle::kfTrafficCollisionRampDown      = 0.01f;  // flt_82002138 == 0x3C23D70A

// CollisionPolicyAttachedToVehicle::Construct (0x82224890). A plain function of this file, not a header inline: its callers
// keep values in r5 and r6 across the call (0x822295FC, 0x8222C0C8, 0x82244BF8), which the compiler does only when the
// callee's code is known and the linker cannot replace it. It leaves mfTrafficCollisionResolution,
// mbResetVehicleCollision and mPitchMover.mfCenteringRate alone, as ARTIST does.
void CollisionPolicyAttachedToVehicle::Construct(bool lbDoVehicleCollision)
{
    // 0x822248D0  stb 0, 4(this)  -- the CollisionPolicy base's own failure flag.
    ClearFailed();

    // 0x822248D4..0x822248E4 -- an inlined VehicleRef::Construct() followed by the
    // E_PLAYER_CAR arm of VehicleRef::Set: byte-for-byte the same four stores, same order.
    mAttachedTo.Construct();
    mAttachedTo.Set(BrnDirector::VehicleRef::E_PLAYER_CAR,
                    static_cast<EActiveRaceCarIndex>(0), 0u);

    // 0x822248E8  stw 0, 0x170(this)                        -- the car-to-camera box emptied.
    mCarToCamera.Construct();

    // 0x822248EC  stfs flt_820037C8 (-1.0f), 0x210(this)   -- GroundConstraint::Construct, inlined:
    // 0x822248F0  stw 0, 0x1C0(this)                          its height, then its box emptied.
    mGroundConstraint.Construct();

    // 0x822248F4..0x82224908 (r10 = this + 0x10)            -- FrustrumCollisionResolver::Construct, inlined.
    mFrustrumCollisionResolver.Construct();

    // 0x8222490C..0x82224928 -- the bool block, in the console's (scrambled) store order.
    mbFailOnContact       = 0;                    // 0x8222490C stb 0, 0x24A
    mbTestAgainstWorldOnly= 0;                    // 0x82224910 stb 0, 0x24C
    mbUseGroundConstraint = 0;                    // 0x82224914 stb 0, 0x24B
    mbUseFrustrumResolver = 0;                    // 0x82224918 stb 0, 0x24D
    mbSmoothRadiusChanges = 0;                    // 0x8222491C stb 0, 0x249
    mbDoVehicleCollision  = lbDoVehicleCollision;   // 0x82224924 stb r4, 0x24F  <- THE ARGUMENT
    mbAutoElevate         = 1;                    // 0x82224928 stb 1, 0x248

    // The minimum elevation starts at -89 degrees (flt_82008610), i.e. no floor. DWARF h:74, inlined.
    mPitchMover.Construct(-89.0f);                // 0x8222492C / 0x82224930 stfs 0x238, 0x234

    // 0x82224934 / 0x8222493C -- the two tail floats Construct seeds.
    // +0x23C is loaded from the .data global 0x82CDA560, not from an immediate: Camera::KF_DEFAULT_NEAR_CLIP_DISTANCE,
    // the cell Camera::GetNearClipDistance returns (0x82205BB0) and the director's "Clipping" debug page tunes.
    mfMaxRadius          = rw::math::fpu::MAX_FLOAT;   // 0x82224934 stfs flt_8200173C, 0x240
    mfDesiredNearClip    = Camera::KF_DEFAULT_NEAR_CLIP_DISTANCE;   // 0x8222493C stfs flt_82CDA560, 0x23C
}

// ----------------------------------------------------------------------------
// BrnDirector::Camera::CollisionPolicyAttachedToVehicle::SetDesiredHeight @0x821F3950
//   li    r10, 1
//   stb   r10, 0x24B(this)     ; mbUseGroundConstraint = 1  (set BEFORE the assert)
//   lfs   f0, flt_82001CC0     ; 0.0f
//   fcmpu cr6, f31, f0         ; lfDesiredHeight vs 0.0f
//   bgt   skip                 ; assert when NOT (lfDesiredHeight > 0.0f)
//   ... Begin/Fire/End assert "lfDesiredHeight > 0.0f" ...
//   stfs  f31, 0x210(this)     ; mGroundConstraint.mfDesiredHeight = lfDesiredHeight
// ----------------------------------------------------------------------------
void CollisionPolicyAttachedToVehicle::SetDesiredHeight(f32 lfDesiredHeight)
{
    // RENAMED 2026-08-01 (was mbHaveDesiredHeight): the DWARF's eighth-from-last bool at
    // +0x24B is mbUseGroundConstraint, and GenerateSceneQueries @0x8225274C gates
    // GroundConstraint::GenerateSceneQueries on it -- i.e. asking for a desired height IS
    // asking for the ground constraint.
    mbUseGroundConstraint = 1;                                        // stb 1, 0x24B (before assert)
    CGS_ASSERT_AT(lfDesiredHeight > 0.0f,
        "lfDesiredHeight > 0.0f",
            "..\\..\\..\\GameSource\\Director/Camera/BrnCollisionPolicy.h", 489 /* ARTIST 0x821F398C */);     // fcmpu f31, 0.0f; bgt

    // +0x210 is mGroundConstraint (+0x1C0)'s own mfDesiredHeight (+0x50): the inlined
    // GroundConstraint::SetDesiredHeight (DWARF BrnCollisionPolicy.h:313). Until 2026-09-28 the
    // policy modelled it as a flat float of its own.
    mGroundConstraint.SetDesiredHeight(lfDesiredHeight);             // stfs f31, 0x210(this)
}

// ----------------------------------------------------------------------------
// GenerateSceneQueries @0x82252690 (DWARF .cpp:75). r31 = this, r30 = lrSharedInfo, r27 = lrCamera.
//   0x822526C0  mbAutoElevate (+0x248) ; beq 0x82252738
//   0x822526CC  v1 = the vehicle's position (VehicleRef::Get(this + 0x220, info +0x1C) + 0x1F0 + 0x30),
//               v2 = the camera's (+0x30) ; bl GetPitchAboutPointRads            -> the pitch, a splat
//   0x822526F0  minimum = mPitchMover.mfCurrentValue (+0x238) * flt_82001744      fmuls: degrees -> radians
//   0x82252714  vcmpgtfp. minimum > pitch ; the ALL-lanes bit (CR6 bit 24) -- both are splats, so a NaN on either
//               side is a false compare and skips the lift
//   0x82252730  vsubfp v2 = minimum - pitch ; bl ApplyPitchAboutPointRads(camera transform, vehicle position, v2)
//   0x82252750  v126 = the camera's position (after the lift), v127 = the vehicle's
//   0x8225274C  mbUseGroundConstraint (+0x24B) -> GroundConstraint::GenerateSceneQueries(this + 0x1C0, camera,
//               info +0x60 (the E_WORLD step), info +0x08 (the request interface))
//   0x82252774  the flags: subfic / subfe / clrrwi / rlwinm / addi 0x1E -> mbTestAgainstWorldOnly ? 2 : 0x1E
//   0x82252778  mbUseFrustrumResolver (+0x24D) ; beq 0x82252838 (the plain arm)
//   the frustum arm:
//   0x82252798  mbResetVehicleCollision (+0x24E) -> cleared (stb 0) and the resolution is 0 (flt_82001CC0); else
//   0x822527BC  VehicleRef::Get again ; its mfSpeedMPH (+0x3CC) < 35 (flt_82009D58; fcmpu, bge TAKEN unordered, so a
//               NaN speed eases DOWN): t = fmadds(1 - t, 0.05, t) (fsubs flt_82001C98 - t ; flt_820047C8), else
//               t = fmadds(-t, 0.01, t) (fneg ; flt_82002138)
//   0x8225280C  stfs -> mfTrafficCollisionResolution (+0x244)
//   0x82252830  FrustrumCollisionResolver::GenerateSceneQueries(this + 0x10, info, camera, v1 = the vehicle's
//               position, v2 = splat(+0x244), v3 = splat(mfDesiredNearClip +0x23C), r6 = mbDoVehicleCollision
//               (+0x24F)) -> done
//   the plain arm:
//   0x82252838  LineTestNearest(info +0x08, this + 0x170 (mCarToCamera), flags, 0xFF, v1 = the vehicle's position,
//               v2 = the camera's, r7 = the vehicle's entity (+0x3C8), r8 = 1 E_EXCLUDE_ALL_CHILD_PARTS)
// ----------------------------------------------------------------------------
void CollisionPolicyAttachedToVehicle::GenerateSceneQueries(const CollisionPolicySharedInfo& lrSharedInfo,
                                                            Camera& lrCamera)
{
    if (mbAutoElevate)
    {
        const Matrix44Affine& lCarTransform = mAttachedTo.Get(lrSharedInfo.mpAllVehicleData)->mRaceCarState.mTransform;   // DWARF :80
        const VecFloat lElevation    = Utils::GetPitchAboutPointRads(lCarTransform.GetW(), lrCamera.mTransform.GetW());   // DWARF :83
        const VecFloat lMinElevation = VecFloat(mPitchMover.mfCurrentValue * rw::math::fpu::DEGREES_TO_RADIANS);        // :86
        if (lMinElevation > lElevation)
            Utils::ApplyPitchAboutPointRads(lrCamera.mTransform, lCarTransform.GetW(), lMinElevation - lElevation);
    }

    const Vector3 lStart = mAttachedTo.Get(lrSharedInfo.mpAllVehicleData)->mRaceCarState.mTransform.GetW();   // DWARF :93 (the vehicle)
    const Vector3 lEnd   = lrCamera.mTransform.GetW();                                                         // DWARF :94 (the camera)

    if (mbUseGroundConstraint)
        mGroundConstraint.GenerateSceneQueries(lrCamera, lrSharedInfo.mTimestep.Get(Timestep::E_WORLD),
                                               lrSharedInfo.mpRequestInterface);

    const u8 lTestAgainst = mbTestAgainstWorldOnly ? 2u : 0x1Eu;                  // DWARF :107

    if (mbUseFrustrumResolver)
    {
        if (mbResetVehicleCollision)
        {
            mbResetVehicleCollision      = false;
            mfTrafficCollisionResolution = 0.0f /* 0x82001CC0 */;
        }
        else
        {
            const f32 lfRaceCarSpeed = mAttachedTo.Get(lrSharedInfo.mpAllVehicleData)->mRaceCarState.mfSpeedMPH;   // DWARF :127
            if (lfRaceCarSpeed < kfSpeedLimitForTrafficCollision)
                mfTrafficCollisionResolution =
                    (1.0f /* 0x82001C98 */ - mfTrafficCollisionResolution) * kfTrafficCollisionRampUp
                    + mfTrafficCollisionResolution;   // fmadds 0x822527FC
            else
                mfTrafficCollisionResolution =
                    (0.0f /* 0x82001CC0 */ - mfTrafficCollisionResolution) * kfTrafficCollisionRampDown
                    + mfTrafficCollisionResolution;   // fneg+fmadds 0x822527F4
        }

        mFrustrumCollisionResolver.GenerateSceneQueries(lrSharedInfo, lrCamera, lStart,
                                                        mfTrafficCollisionResolution, mfDesiredNearClip, mbDoVehicleCollision);
        return;
    }

    lrSharedInfo.mpRequestInterface->LineTestNearest(
        mCarToCamera, lTestAgainst, 0xFFu, lStart, lEnd,
        CgsSceneManager::EntityId(static_cast<u32>(mAttachedTo.Get(lrSharedInfo.mpAllVehicleData)->mRaceCarState.mEntityId)),
        CgsSceneManager::SceneManagerIO::E_EXCLUDE_ALL_CHILD_PARTS);
}

// ----------------------------------------------------------------------------
// ProcessSceneQueryResults @0x82252888 (DWARF .cpp:153). r31 = this, r29 = lrSharedInfo, r30 = lrCamera.
//   0x822528C4  v126 = the camera's position BEFORE the resolve
//   0x822528E0  v127 = the vehicle's position ; bl ResolveCollisions(info, camera, v1 = v127)  -- both arms
//   0x822528EC  mbAutoElevate || mbSmoothRadiusChanges, else done
//   0x82252904  the two radii, |vehicle - camera before| (f31) and |vehicle - camera after| (f30): ConsoleLength
//   0x822529AC  mbAutoElevate          -> UpdateMinElevation(info, f1 = before, f2 = after, r7 = camera)
//   0x822529C8  mbSmoothRadiusChanges  -> UpdateRadius(camera, f1 = before, f2 = after,
//                                         v1 = camera (re-read @0x822529D4) - vehicle)
// ----------------------------------------------------------------------------
void CollisionPolicyAttachedToVehicle::ProcessSceneQueryResults(const CollisionPolicySharedInfo& lrSharedInfo,
                                                                Camera& lrCamera)
{
    const Vector3 lCameraPreResolve = lrCamera.mTransform.GetW();                                          // DWARF :155
    const Vector3 lCarPos           = mAttachedTo.Get(lrSharedInfo.mpAllVehicleData)->mRaceCarState.mTransform.GetW();   // :156

    ResolveCollisions(lrSharedInfo, lrCamera, lCarPos);

    if (mbAutoElevate || mbSmoothRadiusChanges)
    {
        const Vector3& lCameraPostResolve = lrCamera.mTransform.GetW();                                    // :162
        const f32 lfOriginalDistance = rw::math::vpu::Magnitude(lCarPos - lCameraPreResolve);              // :164
        const f32 lfAdjustedDistance = rw::math::vpu::Magnitude(lCarPos - lCameraPostResolve);             // :165

        if (mbAutoElevate)
            UpdateMinElevation(lrSharedInfo, lfOriginalDistance, lfAdjustedDistance, lrCamera);

        if (mbSmoothRadiusChanges)
            UpdateRadius(lrCamera, lfOriginalDistance, lfAdjustedDistance, lCameraPostResolve - lCarPos);
    }
}

// ----------------------------------------------------------------------------
// ResolveCollisions @0x82224948 (DWARF .cpp:185). r31 = this, r28 = lrSharedInfo, r30 = lrCamera, v1 = lVehiclePosition.
//   0x82224960  mbUseFrustrumResolver ; beq 0x82224980
//   0x82224974  the frustum arm: FrustrumCollisionResolver::ProcessSceneQueryResults(this + 0x10, info, camera, v1,
//               r6 = a stack Vector3 nothing reads) -> the answer ; b 0x822249C4
//   0x82224980  the plain arm: ResolveLineTestNearestUsingNormalStrict(this + 0x170, camera +0x30,
//               flt_82001C98 = 1.0)
//   0x82224994  `lwz 0x170 ; cmpwi 2 ; beq` + "meState == E_STATE_GOT_PACKAGE" (BrnPostBox.h:110): an inlined
//               GetPackage whose answer is unused (plain arm only)
//   0x822249C4  moved && mbFailOnContact (+0x24A) -> CollisionPolicy::Fail(this, camera, 0 = E_FAILED_COLLISION)
//   0x822249EC  mbUseGroundConstraint -> GroundConstraint::ProcessSceneQueryResults(this + 0x1C0, info +0x60, camera)
//   0x82224A08  stw 0, 0x170 -- the car-to-camera box emptied, whatever happened (both arms)
// ----------------------------------------------------------------------------
void CollisionPolicyAttachedToVehicle::ResolveCollisions(const CollisionPolicySharedInfo& lrSharedInfo,
                                                         Camera& lrCamera, Vector3 lVehiclePosition)
{
    bool lbMoved;
    if (mbUseFrustrumResolver)
    {
        Vector3 lPlaneNormal;
        lbMoved = mFrustrumCollisionResolver.ProcessSceneQueryResults(lrSharedInfo, lrCamera, lVehiclePosition,
                                                                      lPlaneNormal);
    }
    else
    {
        lbMoved = Utils::ResolveLineTestNearestUsingNormalStrict(mCarToCamera, lrCamera.mTransform.wAxis,
                                                                 1.0f /* 0x82001C98 */);
        (void)mCarToCamera.GetPackage();
    }

    if (lbMoved && mbFailOnContact)
        Fail(lrCamera, ValidityAccount::E_FAILED_COLLISION);

    if (mbUseGroundConstraint)
        mGroundConstraint.ProcessSceneQueryResults(lrSharedInfo.mTimestep.Get(Timestep::E_WORLD), lrCamera);

    mCarToCamera.Clear();
}

// ----------------------------------------------------------------------------
// UpdateRadius @0x8220E4D0 (DWARF .cpp:220). f1 = lfOldRadius, f2 = lfNewRadius, v1 = lVehicleToCamera.
//   0x8220E4D8  fadds new + flt_82002138 ; fcmpu old, that ; ble 0x8220E4F8  (TAKEN unordered)
//   0x8220E4E4  fcmpu mfMaxRadius, new ; ble 0x8220E4F8                      (TAKEN unordered)
//   0x8220E4F0  both greater: mfMaxRadius = new -- a pull-in snaps the radius in
//   0x8220E4F8  else mfMaxRadius = fmadds(old - mfMaxRadius, flt_82004014 = 0.1, mfMaxRadius) -- eases toward old
//   0x8220E514  fcmpu new, mfMaxRadius ; blelr (TAKEN unordered)
//   0x8220E51C  new > mfMaxRadius: camera += lVehicleToCamera * ((mfMaxRadius - new) / new)   fsubs, fdivs, then
//               vmaddfp over the four lanes (0x8220E53C) -- the eye goes back to mfMaxRadius along the same ray
// ----------------------------------------------------------------------------
void CollisionPolicyAttachedToVehicle::UpdateRadius(Camera& lCamera, f32 lfOriginalDistance, f32 lfAdjustedDistance,
                                                    Vector3 lCarToAdjustedCamera)
{
    const f32 lfAllPurposeEpsilon = 0.01f /* 0x82002138 */;
    const f32 kfRelaxRate = 0.1f /* 0x82004014 */;
    if (lfOriginalDistance > lfAdjustedDistance + lfAllPurposeEpsilon && mfMaxRadius > lfAdjustedDistance)
        mfMaxRadius = lfAdjustedDistance;
    else
        mfMaxRadius += (lfOriginalDistance - mfMaxRadius) * kfRelaxRate;

    if (lfAdjustedDistance > mfMaxRadius)
        lCamera.mTransform.GetW() += lCarToAdjustedCamera
            * rw::math::vpu::VecFloat((mfMaxRadius - lfAdjustedDistance) / lfAdjustedDistance);
}

// ----------------------------------------------------------------------------
// UpdateMinElevation @0x822405B8 (DWARF .cpp:251). r31 = this, r4 = lrSharedInfo, f1 = lfOldRadius (f30),
// f2 = lfNewRadius (f31), r7 = lrCamera (r30); f28 = info +0x68 (the E_GAME step).
//   0x822405F4..0x82240660  the SmoothMover parameters on the stack (literals, DWARF lPitchMoverParams :253), f2 = 0
//   0x82240618  fcmpu new + 0.01, old ; bge 0x822406C8 (TAKEN unordered): no pull-in -> Update with force 0
//   0x82240684  pulled in: pitch = GetPitchAboutPointRads(vehicle position, camera position) ; pitch *= 57.29578
//   0x822406B8  fsel(pitch - value, pitch, value) -> mPitchMover.mfCurrentValue (+0x238): the minimum elevation
//               rises to the camera's own pitch (a NaN difference keeps it)
//   0x82240698  fcmpu new, 3.0 ; bge 0x822406F8 (TAKEN unordered)       new < 3: force 1
//   0x822406F8  old - 3.0 ; fcmpu that, 0.01 ; ble 0x82240730 (TAKEN unordered)   not above: force 1
//   0x82240710  t = (new - 3) / (old - 3) ; force = (1 - t)^6 as ((1-t)^2)^2 * (1-t)^2 (fmuls, fmuls, fmuls)
//   0x822406D4  SmoothMover::Update(this + 0x230, f28, force, &parameters)
// ----------------------------------------------------------------------------
void CollisionPolicyAttachedToVehicle::UpdateMinElevation(const CollisionPolicySharedInfo& lSharedInfo,
                                                          f32 lfOriginalDistance, f32 lfAdjustedDistance, Camera& lCamera)
{
    Utils::SmoothMover::Parameters lPitchMoverParams;
    lPitchMoverParams.mbUseCentering       = false;
    lPitchMoverParams.mbUseLimits          = true;
    lPitchMoverParams.mfBrakingLag         = 0.5f;       // flt_82001DA0, lfs 0x82240600
    lPitchMoverParams.mfNormalLag          = 0.5f;
    lPitchMoverParams.mfCenteringRate      = 0.05f;      // flt_820047C8, lfs 0x8224061C
    lPitchMoverParams.mfCenteringRateBlend = 0.05f;
    lPitchMoverParams.mfDampeningRange     = 35.0f;      // flt_82009D58, lfs 0x8224062C
    lPitchMoverParams.mfMinValue           = -70.0f;     // flt_82009D54, lfs 0x82240638
    lPitchMoverParams.mfMaxValue           = 70.0f;      // flt_820051BC, lfs 0x82240644
    lPitchMoverParams.mfMaxSpeed           = 180.0f;     // flt_820025FC, lfs 0x82240650
    lPitchMoverParams.mfDeadZoneHalfSize   = 0.0f;       // flt_82001CC0, lfs 0x8224065C

    const f32 kfMinAllowedDistance = 3.0f /* 0x82004270 */;                              // DWARF :267
    const f32 lfTimestep           = lSharedInfo.mTimestep.Get(Timestep::E_GAME);         // DWARF :268 (f28, 0x822405E0)
    const f32 lfAllPurposeEpsilon  = 0.01f /* 0x82002138 */;                                   // DWARF :269 (f29, 0x822405EC)

    if (lfAdjustedDistance + lfAllPurposeEpsilon < lfOriginalDistance)
    {
        const VecFloat lElevation = Utils::GetPitchAboutPointRads(
            mAttachedTo.Get(lSharedInfo.mpAllVehicleData)->mRaceCarState.mTransform.GetW(), lCamera.mTransform.GetW());   // DWARF :275
        mPitchMover.SetCurrentValue(rw::math::fpu::Max(lElevation.GetFloat() * rw::math::fpu::RADIANS_TO_DEGREES,
                                                       mPitchMover.GetCurrentValue()));

        if (lfAdjustedDistance < kfMinAllowedDistance)
        {
            mPitchMover.Update(lfTimestep, 1.0f /* 0x82001C98 */, lPitchMoverParams);
        }
        else
        {
            const f32 lfMovementRange = lfOriginalDistance - kfMinAllowedDistance;                          // DWARF :291
            if (lfMovementRange > lfAllPurposeEpsilon)
            {
                const f32 lfIncreaseForce   = 1.0f /* 0x82001C98 */ - (lfAdjustedDistance - kfMinAllowedDistance) / lfMovementRange;   // :294
                const f32 lfIncreaseForceSq = lfIncreaseForce * lfIncreaseForce;                                       // :295
                mPitchMover.Update(lfTimestep, lfIncreaseForceSq * lfIncreaseForceSq * lfIncreaseForceSq, lPitchMoverParams);
            }
            else
            {
                mPitchMover.Update(lfTimestep, 1.0f /* 0x82001C98 */, lPitchMoverParams);
            }
        }
    }
    else
    {
        const float kfLoweringRate = 0.0f /* 0x82001CC0 */;                                                   // :307
        mPitchMover.Update(lfTimestep, kfLoweringRate, lPitchMoverParams);
    }
}

// ============================================================================
// FrustrumCollisionResolver (DWARF BrnCollisionPolicy.cpp) -- piece 6a.
// ============================================================================

// ----------------------------------------------------------------------------
// FrustrumCollisionResolver::GenerateSceneQueries @0x82252540 (DWARF BrnCollisionPolicy.cpp:97). r31 = this,
// r29 = lSharedInfo, r30 = lCamera, r6 = lbResolveVehicleCollisions; v126 = lTarget, v127 = lVehicleResolveAmount,
// v125 = lDesiredNearClip.
//   0x82252584  lbResolveVehicleCollisions ; beq 0x82252604
//   0x82252588..0x822525D8  !IsZero(lVehicleResolveAmount, kvfMinVehicleResolveAmount): |amount| (vandc of the sign
//               mask vslw(-1, -1)) > the minimum (vcmpgtfp), the four lanes' top bytes gathered by the vperm control
//               0x0004080C and tested as one word -- ANY lane; a NaN lane counts as zero
//   0x822525EC  ResolveVehicleCollisions(this, info +0x1C (mpAllVehicleData), v1 = the camera's position (+0x30),
//               r5 = lCamera, v2 = lTarget)
//   0x822525F0  mVehicleResolveVector *= lVehicleResolveAmount (vmulfp128), called or not
//   0x82252604  else mVehicleResolveVector = 0 (vspltisw 0 ; stvx128)
//   0x82252634  CalculateFrustumLineTests(v1 = lDesiredNearClip, lCamera, v2 = lTarget, &lForward, &lUp, &lLeft,
//               &lStart, &lEnd)
//   0x82252668  RequestFrustumLineTests(info +0x08 (mpRequestInterface), lStart, lLeft, lUp, lEnd, lForward)
// ----------------------------------------------------------------------------
void FrustrumCollisionResolver::GenerateSceneQueries(const CollisionPolicySharedInfo& lSharedInfo, Camera& lCamera,
                                                     Vector3 lTarget, VecFloat lVehicleResolveAmount,
                                                     VecFloat lDesiredNearClip, bool lbResolveVehicleCollisions)
{
    Vector3 lForward;   // DWARF :100
    Vector3 lUp;        // :101
    Vector3 lLeft;      // :102
    Vector3 lStart;     // :103
    Vector3 lEnd;       // :104

    if (lbResolveVehicleCollisions)
    {
        if (!rw::math::vpu::IsZero(lVehicleResolveAmount, kvfMinVehicleResolveAmount))
        {
            ResolveVehicleCollisions(lSharedInfo.mpAllVehicleData, lCamera.mTransform.GetW(), lCamera, lTarget);
        }
        mVehicleResolveVector *= lVehicleResolveAmount;
    }
    else
    {
        mVehicleResolveVector.SetZero();
    }

    CalculateFrustumLineTests(lDesiredNearClip, lCamera, lTarget, lForward, lUp, lLeft, lStart, lEnd);
    RequestFrustumLineTests(lSharedInfo.mpRequestInterface, lStart, lLeft, lUp, lEnd, lForward);
}

// ----------------------------------------------------------------------------
// FrustrumCollisionResolver::CalculateFrustumLineTests @0x8220DDE8 (DWARF BrnCollisionPolicy.cpp:358). r30 = lCamera,
// r29 / r28 / r27 / r26 / r25 = &lForward / &lUp / &lLeft / &lStart / &lEnd; v1 = lDesiredNearClip, v124 = lTarget.
//   0x8220DE48  lNewClipDistance = lDesiredNearClip * 2                                        vmulfp128
//   0x8220DE30  the field of view in radians: (mfFOV (+0x58) + kfFOVBodgeAmount) * flt_82001744   fadds, fmuls
//   0x8220DE70  tan = XMVectorTan(0.5 * that)                                                   vmulfp128, bl 0x821F0788
//   0x8220DE74  lViewportHalfWidth = tan * lNewClipDistance                                    vmulfp128
//   0x8220DE88  > sMaxViewportHalfWidth (vcmpgtfp., ALL lanes: a NaN fails): lNewClipDistance *=
//               sMaxViewportHalfWidth / lViewportHalfWidth (the SDK's operator/: vrefp and two Newton-Raphson steps,
//               ConsoleVpu::Divide) and the width becomes the maximum
//   0x8220DEE0  1 / mfAspectRatio (+0x5C)                                                       fdivs flt_82001C98
//   0x8220DF0C  lViewportHalfHeight = (tan * that) * lNewClipDistance                          vmulfp128 x2
//   0x8220DF10  > sMaxViewportHalfHeight: the same clamp
//   0x8220DF68  Camera::SetCustomNearClipDistance, inlined: mbHasCustomNearClipDistance (+0x15D) = 1 and
//               mfCustomNearClipDistance (+0x150) = lane 0 of lNewClipDistance * 0.5
//   0x8220DF84..0x8220DFA8  lForward = the z axis * lNewClipDistance ; lUp = the y axis * lViewportHalfHeight ;
//               lLeft = the x axis * lViewportHalfWidth (vmulfp128) ; lStart = lTarget ; lEnd = the w axis
//   0x8220DFAC..0x8220E1A0  the IsValid assert on the camera's transform (BrnCollisionPolicy.cpp:390, a formatted
//               matrix message)
// ----------------------------------------------------------------------------
void FrustrumCollisionResolver::CalculateFrustumLineTests(VecFloat lDesiredNearClip, Camera& lCamera, Vector3 lTarget,
                                                          Vector3& lForward, Vector3& lUp, Vector3& lLeft,
                                                          Vector3& lStart, Vector3& lEnd)
{
    VecFloat lNewClipDistance = lDesiredNearClip * rw::math::vpu::GetVecFloat_Two();                          // DWARF :361
    const VecFloat lHorizontalHalfFOV = rw::math::vpu::Tan(rw::math::vpu::GetVecFloat_Half()
        * ((lCamera.mfFOV + kfFOVBodgeAmount) * rw::math::fpu::DEGREES_TO_RADIANS));                  // :364
    VecFloat lViewportHalfWidth = lHorizontalHalfFOV * lNewClipDistance;                                      // :365
    if (lViewportHalfWidth > sMaxViewportHalfWidth)
    {
        lNewClipDistance   = lNewClipDistance * (sMaxViewportHalfWidth / lViewportHalfWidth);
        lViewportHalfWidth = sMaxViewportHalfWidth;
    }

    VecFloat lViewportHalfHeight = lHorizontalHalfFOV * (1.0f /* 0x82001C98 */ / lCamera.mfAspectRatio)
                                 * lNewClipDistance;                                                          // :373
    if (lViewportHalfHeight > sMaxViewportHalfHeight)
    {
        lNewClipDistance    = lNewClipDistance * (sMaxViewportHalfHeight / lViewportHalfHeight);
        lViewportHalfHeight = sMaxViewportHalfHeight;
    }

    lCamera.SetCustomNearClipDistance(lNewClipDistance * rw::math::vpu::GetVecFloat_Half());

    lForward = lCamera.GetTransform().GetZ() * lNewClipDistance;
    lUp      = lCamera.GetTransform().GetY() * lViewportHalfHeight;
    lLeft    = lCamera.GetTransform().GetX() * lViewportHalfWidth;
    lStart   = lTarget;
    lEnd     = lCamera.GetTransform().GetW();

    CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lCamera.GetTransform()), lCamera.GetTransform(),
                         "..\\..\\..\\GameSource\\Director/Camera/BrnCollisionPolicy.cpp", 390);
}

// ----------------------------------------------------------------------------
// FrustrumCollisionResolver::RequestFrustumLineTests @0x8223FD70 (DWARF BrnCollisionPolicy.cpp:402). r31 = this,
// r30 = lpRequestInterface; v124 = lStart, v123 = lLeft, v125 = lUp, v4 = lEnd, v5 = lForward.
//   0x8223FD88  the near plane's centre, lEnd + lForward (v122)
//   per corner, in box order -- mTopLeft (+lLeft +lUp), mTopRight (-lLeft +lUp), mBottomLeft (+lLeft -lUp),
//   mBottomRight (-lLeft -lUp); each sum a vaddfp / vsubfp, the two terms applied left to right:
//     lLineStart = (lStart +- lLeft) +- lUp ; lLineEnd = ((lEnd + lForward) +- lLeft) +- lUp
//     lLineStart' = Normalize(lLineStart - lStart) * sTestStartWidthPadding + lLineStart      (vmaddfp: one rounding)
//     lLineEnd'   = Normalize(lLineEnd - lLineStart) * sTestLengthPadding + lLineEnd          -- the direction is
//                   taken from the UNPADDED start
//     LineTestNearest(lpRequestInterface, box, 2 (world only), 0xFF, lLineStart', lLineEnd',
//                     dword_82CDA790 == 0xFFFFFFFF (K_INVALID_ENTITY_ID), 0 (E_EXCLUDE_ENTITY_ONLY))
//   at 0x8223FE74 / 0x8223FF30 / 0x8223FFE4 / 0x82240098.
// ----------------------------------------------------------------------------
void FrustrumCollisionResolver::RequestFrustumLineTests(const SceneQueryInterface* lpRequestInterface, Vector3 lStart,
                                                        Vector3 lLeft, Vector3 lUp, Vector3 lEnd, Vector3 lForward)
{
    Vector3 lLineStart;   // DWARF :404
    Vector3 lLineEnd;     // :405

    lLineStart = lStart + lLeft + lUp;
    lLineEnd   = lEnd + lForward + lLeft + lUp;
    lpRequestInterface->LineTestNearest(mTopLeft, KU_FRUSTUM_TEST_ENTITY_TYPES, 0xFFu,
        rw::math::vpu::Normalize(lLineStart - lStart) * sTestStartWidthPadding + lLineStart,
        rw::math::vpu::Normalize(lLineEnd - lLineStart) * sTestLengthPadding + lLineEnd,
        CgsSceneManager::K_INVALID_ENTITY_ID, CgsSceneManager::SceneManagerIO::E_EXCLUDE_ENTITY_ONLY);

    lLineStart = lStart - lLeft + lUp;
    lLineEnd   = lEnd + lForward - lLeft + lUp;
    lpRequestInterface->LineTestNearest(mTopRight, KU_FRUSTUM_TEST_ENTITY_TYPES, 0xFFu,
        rw::math::vpu::Normalize(lLineStart - lStart) * sTestStartWidthPadding + lLineStart,
        rw::math::vpu::Normalize(lLineEnd - lLineStart) * sTestLengthPadding + lLineEnd,
        CgsSceneManager::K_INVALID_ENTITY_ID, CgsSceneManager::SceneManagerIO::E_EXCLUDE_ENTITY_ONLY);

    lLineStart = lStart + lLeft - lUp;
    lLineEnd   = lEnd + lForward + lLeft - lUp;
    lpRequestInterface->LineTestNearest(mBottomLeft, KU_FRUSTUM_TEST_ENTITY_TYPES, 0xFFu,
        rw::math::vpu::Normalize(lLineStart - lStart) * sTestStartWidthPadding + lLineStart,
        rw::math::vpu::Normalize(lLineEnd - lLineStart) * sTestLengthPadding + lLineEnd,
        CgsSceneManager::K_INVALID_ENTITY_ID, CgsSceneManager::SceneManagerIO::E_EXCLUDE_ENTITY_ONLY);

    lLineStart = lStart - lLeft - lUp;
    lLineEnd   = lEnd + lForward - lLeft - lUp;
    lpRequestInterface->LineTestNearest(mBottomRight, KU_FRUSTUM_TEST_ENTITY_TYPES, 0xFFu,
        rw::math::vpu::Normalize(lLineStart - lStart) * sTestStartWidthPadding + lLineStart,
        rw::math::vpu::Normalize(lLineEnd - lLineStart) * sTestLengthPadding + lLineEnd,
        CgsSceneManager::K_INVALID_ENTITY_ID, CgsSceneManager::SceneManagerIO::E_EXCLUDE_ENTITY_ONLY);
}

// ----------------------------------------------------------------------------
// FrustrumCollisionResolver::ProcessSceneQueryResults @0x822242F8 (DWARF BrnCollisionPolicy.cpp:443). r29 = this,
// r28 = lCamera, v124 = lTarget, r6 = &lPlaneNormalOut; lSharedInfo (r4) is never read.
//   0x82224320  lPlaneNormalOut = 0 (vspltisw 0 ; stvx128)
//   0x82224324..0x8222436C  kNearClip = lCamera.GetNearClipDistance(), inlined (+0x15D / +0x150 / the +0x140 flag)
//   0x822243A4  twice it (fmuls flt_82001D9C == 2.0) -- the doubled near clip CalculateFrustumLineTests sized
//   0x82224394 / 0x822243D8  (mfFOV + kfFOVBodgeAmount) * flt_82001744 ; 0x822243B8  1 / mfAspectRatio (fdivs)
//   0x822243E8  lForward = the z axis * that (vmulfp128) ; 0x82224404  tan = XMVectorTan(0.5 * the field of view)
//   0x8222440C  lViewportWidth = tan * 2 kNearClip ; 0x82224448  lViewportHeight = (tan * 1 / aspect) * 2 kNearClip
//   0x8222444C  lLeft = the x axis * lViewportWidth ; 0x82224454  lUp = the y axis * lViewportHeight
//   per corner -- lPos RE-READ from the camera's w row before each, since each resolve can move it:
//     lPosToTarget = lTarget - lPos ; the corner = ((lPos + lForward) +- lLeft) +- lUp
//     ResolveLineTestNearestUsingDisplacementAndVector(box, the corner, the camera's w row, lPosToTarget,
//                                                     splat(mfMinDistance +0x150))
//   at 0x82224460 (mTopLeft +lLeft +lUp), 0x8222448C (mTopRight -lLeft +lUp), 0x822244C4 (mBottomLeft +lLeft -lUp),
//   0x822244FC (mBottomRight -lLeft -lUp) -- all four always made; the answers OR-ed (lbHasResolvedAnything)
//   0x82224504..0x82224518  the four boxes emptied (stw 0)
// ----------------------------------------------------------------------------
bool FrustrumCollisionResolver::ProcessSceneQueryResults(const CollisionPolicySharedInfo& lSharedInfo, Camera& lCamera,
                                                         Vector3 lTarget, Vector3& lPlaneNormalOut)
{
    lPlaneNormalOut.SetZero();
    bool lbHasResolvedAnything = false;                                                                       // DWARF :447

    const VecFloat kNearClip(lCamera.GetNearClipDistance() * 2.0f /* 0x82001D9C */);                          // :449
    const VecFloat lHorizontalHalfFOV = rw::math::vpu::GetVecFloat_Half()
        * ((lCamera.mfFOV + kfFOVBodgeAmount) * rw::math::fpu::DEGREES_TO_RADIANS);                           // :451
    const VecFloat lViewportWidth  = rw::math::vpu::Tan(lHorizontalHalfFOV) * kNearClip;                                          // :452
    const VecFloat lViewportHeight = rw::math::vpu::Tan(lHorizontalHalfFOV) * (1.0f /* 0x82001C98 */ / lCamera.mfAspectRatio)
                                   * kNearClip;                                                               // :453

    const Vector3 lForward = lCamera.GetTransform().GetZ() * kNearClip;                                       // :455
    const Vector3 lUp      = lCamera.GetTransform().GetY() * lViewportHeight;                                 // :456
    const Vector3 lLeft    = lCamera.GetTransform().GetX() * lViewportWidth;                                  // :457
    Vector3 lPos;                                                                                             // :458
    Vector3 lPosToTarget;                                                                                     // :459

    lPos         = lCamera.GetTransform().GetW();
    lPosToTarget = lTarget - lPos;
    lbHasResolvedAnything |= Resolve(lSharedInfo, mTopLeft, lPos + lForward + lLeft + lUp, lPosToTarget,
                                     lPlaneNormalOut, lCamera);

    lPos         = lCamera.GetTransform().GetW();
    lPosToTarget = lTarget - lPos;
    lbHasResolvedAnything |= Resolve(lSharedInfo, mTopRight, lPos + lForward - lLeft + lUp, lPosToTarget,
                                     lPlaneNormalOut, lCamera);

    lPos         = lCamera.GetTransform().GetW();
    lPosToTarget = lTarget - lPos;
    lbHasResolvedAnything |= Resolve(lSharedInfo, mBottomLeft, lPos + lForward + lLeft - lUp, lPosToTarget,
                                     lPlaneNormalOut, lCamera);

    lPos         = lCamera.GetTransform().GetW();
    lPosToTarget = lTarget - lPos;
    lbHasResolvedAnything |= Resolve(lSharedInfo, mBottomRight, lPos + lForward - lLeft - lUp, lPosToTarget,
                                     lPlaneNormalOut, lCamera);

    mTopLeft.Clear();
    mTopRight.Clear();
    mBottomLeft.Clear();
    mBottomRight.Clear();
    return lbHasResolvedAnything;
}

// DWARF BrnCollisionPolicy.cpp:503, inlined at the four calls above (0x82224460 / 0x8222448C / 0x822244C4 /
// 0x822244FC): mfMinDistance is splatted for each one.
bool FrustrumCollisionResolver::Resolve(const CollisionPolicySharedInfo& lSharedInfo, LineTestNearestPostBox& lPostBox,
                                        Vector3 lFrustrumPoint, Vector3 lPosToTarget, Vector3& lPlaneNormalInOut,
                                        Camera& lCamera)
{
    return Utils::ResolveLineTestNearestUsingDisplacementAndVector(lPostBox, lFrustrumPoint, lCamera.mTransform.wAxis,
                                                                   lPosToTarget, VecFloat(mfMinDistance));
}

// ----------------------------------------------------------------------------
// FrustrumCollisionResolver::ResolveVehicleCollisions @0x82223890 (DWARF BrnCollisionPolicy.cpp:167). r19 = this,
// r14 = lpAllVehicles, r22 = lCamera; v126 = lCameraPos, v124 = lTarget. Only the chase cam reaches it (its policy is
// the one constructed with mbDoVehicleCollision), and only while the eased traffic resolution is above
// kvfMinVehicleResolveAmount.
//   0x822238C4  lCurrentCameraPos = lCameraPos: the stack copy every ResolveVehicleCollision below lifts
//   0x822238C0..0x82223924  AllVehicleData::GetTraffic, inlined -- `lwz 0xD0` and its "mpTrafficVehicleArray !=
//               NULL" (BrnDirectorAllVehicleData.h:96) -- then GetLength's "Array used before Construct/Clear was
//               called" (CgsArray.h:336)
//   0x8222393C  each traffic vehicle, in array order: GetItem (@0x821FB940), ResolveVehicleCollision(this, its
//               mLocalTransform (+0x00), v1 = its mHalfExtents (+0x50), &lCurrentCameraPos)
//   0x82223968..0x82223BF4  each set bit of the used race cars (+0xC8), ascending -- the attached car included:
//               AllVehicleData::GetRaceCar @0x82205DE8, ResolveVehicleCollision(this, its mRaceCarState.mTransform
//               (+0x1F0), v1 = its mRaceCarState.mHalfExtent (+0x350), &lCurrentCameraPos)
//   0x82223C20  lResolveVector = lCurrentCameraPos - lCameraPos
//   0x82223C34  mVehicleResolveVector += Max(lResolveVector - mVehicleResolveVector, 0)  (vsubfp, vmaxfp128, vaddfp):
//               a lift is taken at once ...
//   0x82223C54  ... and let go at kvfVehicleCollisionReturnSpeed a frame: mVehicleResolveVector =
//               (lResolveVector - mVehicleResolveVector) * that + mVehicleResolveVector (one vmaddfp)
//   0x82223C60  the camera's position += mVehicleResolveVector
//   0x82223C84  lvfDist = Max(the z axis . (lTarget - the camera's position), KVF_MIN_CAMERA_DIST)  vmsum3fp128, vmaxfp
//   0x82223C90..0x82223CB4  lvfAngle = XMVectorATan(mVehicleResolveVector.y / lvfDist) -- the SDK's operator/ (vrefp
//               and two Newton-Raphson steps, ConsoleVpu::Divide)
//   0x82223CC4 / 0x82223D80 / 0x82223E28  three tripwires on the angle (BrnCollisionPolicy.cpp:207 / :208 / :209,
//               a formatted float message), each `vcmpeqfp128. angle, angle`: all three fire on a NaN
//   0x82223ECC..0x822240AC  Matrix44AffineFromXRotationAngle(lvfAngle) (XRotation above)
//   0x822240A4..0x8222411C  the camera's transform = that rotation * the transform (ConsoleVpu::Mult): the eye pitched
//               about its own x axis by the angle the lift subtends at the target, and its position carried with it
//   0x82224104..0x822242E0  the IsValid assert on the new transform (BrnCollisionPolicy.cpp:214)
// ----------------------------------------------------------------------------
void FrustrumCollisionResolver::ResolveVehicleCollisions(const AllVehicleData* lpAllVehicles, Vector3 lCameraPos,
                                                         Camera& lCamera, Vector3 lTarget)
{
    Vector3 lCurrentCameraPos = lCameraPos;   // DWARF :169
    Vector3 lStartPosition    = lCameraPos;   // :170

    const CgsContainers::Array<BrnTraffic::BrnTrafficIO::TrafficDirectorEntity, 32u>* lpAllTraffic = lpAllVehicles->GetTraffic();   // :171
    CGS_ASSERT_AT(lpAllTraffic != 0, "mpTrafficVehicleArray != NULL", "..\\..\\..\\GameSource\\Director/Utils/BrnDirectorAllVehicleData.h", 96);
    const s32 liNumTrafficVehicles = static_cast<s32>(lpAllTraffic->GetLength());                             // :172
    for (s32 liTrafficIndex = 0; liTrafficIndex < liNumTrafficVehicles; ++liTrafficIndex)
    {
        const BrnTraffic::BrnTrafficIO::TrafficDirectorEntity* lpTrafficVehicle =
            &lpAllTraffic->GetItem(static_cast<u32>(liTrafficIndex));                                         // :177
        ResolveVehicleCollision(lpTrafficVehicle->mLocalTransform, lpTrafficVehicle->mHalfExtents, lCurrentCameraPos);
    }

    for (s32 liRaceCarIndex = lpAllVehicles->GetUsedRaceCarsBitArray().GetFirstNonZeroBit(); liRaceCarIndex != -1;
         liRaceCarIndex = lpAllVehicles->GetUsedRaceCarsBitArray().GetNextNonZeroBit(liRaceCarIndex))
    {
        const VehicleInfo* lpRaceCar = &lpAllVehicles->GetRaceCar(static_cast<EActiveRaceCarIndex>(liRaceCarIndex));   // :184
        ResolveVehicleCollision(lpRaceCar->mRaceCarState.mTransform, lpRaceCar->mRaceCarState.mHalfExtent,
                                lCurrentCameraPos);
    }

    const Vector3 lResolveVector = lCurrentCameraPos - lStartPosition;                                        // :189
    mVehicleResolveVector += rw::math::vpu::Max(lResolveVector - mVehicleResolveVector, rw::math::vpu::GetVector3_Zero());
    mVehicleResolveVector = rw::math::vpu::Lerp(mVehicleResolveVector, lResolveVector, kvfVehicleCollisionReturnSpeed);

    lCamera.mTransform.Pos() += mVehicleResolveVector;
    const VecFloat lvfDist = rw::math::vpu::Max(
        rw::math::vpu::Dot(lCamera.GetTransform().GetZ(), lTarget - lCamera.GetTransform().GetW()), KVF_MIN_CAMERA_DIST);   // :200
    const VecFloat lvfAngle = rw::math::vpu::ATan(mVehicleResolveVector.Y() / lvfDist);                       // :205
    CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lvfAngle), static_cast<f32>(lvfAngle),
                         "..\\..\\..\\GameSource\\Director/Camera/BrnCollisionPolicy.cpp", 207);
    CGS_ASSERT_STREAM_AT(!rw::math::vpu::IsNaN(lvfAngle), static_cast<f32>(lvfAngle),
                         "..\\..\\..\\GameSource\\Director/Camera/BrnCollisionPolicy.cpp", 208);
    CGS_ASSERT_STREAM_AT(lvfAngle == lvfAngle, static_cast<f32>(lvfAngle),
                         "..\\..\\..\\GameSource\\Director/Camera/BrnCollisionPolicy.cpp", 209);

    lCamera.SetTransform(XRotation(static_cast<f32>(lvfAngle)) * lCamera.GetTransform());
    CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lCamera.GetTransform()), lCamera.GetTransform(),
                         "..\\..\\..\\GameSource\\Director/Camera/BrnCollisionPolicy.cpp", 214);
}

// ----------------------------------------------------------------------------
// FrustrumCollisionResolver::ResolveVehicleCollision @0x8220DBC8 (DWARF BrnCollisionPolicy.cpp:223). r4 =
// &lTrafficTransform, v1 = lTrafficExtentsIn, r5 = &lCurrentCameraPos.
//   0x8220DC18..0x8220DC34  (Pos().y - lTrafficExtentsIn.y) - kvfDistBelowCarToIgnoreCollision > the camera's y
//               (vsubfp, vsubfp, vcmpgtfp.): a camera that far under the vehicle's underside is left alone
//   0x8220DC84  lTrafficAxisUp = the y column {x.y, y.y, z.y, w.y} (vmrghw / vmrglw)
//   0x8220DC8C  lvfDistanceSq = |Pos() - the camera|^2 (vsubfp128, vmsum3fp128)
//   0x8220DC94  lTrafficExtents = lTrafficExtentsIn * ((1 - lTrafficAxisUp) * kvfHorizontalExtentsScale + 1)
//               (vsubfp, vmaddfp, vmulfp128) -- an axis lying flat is widened by the scale
//   0x8220DCA4  lvfTrafficRadiusSq = |lTrafficExtents * 2|^2 ; lvfDistanceSq < it (vcmpgtfp., ALL lanes: a NaN
//               fails), else done
//   0x8220DCE0  lCameraPosFlattened = the camera with y = Pos().y (vrlimi128)
//   0x8220DD3C  lInverseTrafficTransform = InverseOfMatrixWithOrthonormal3x3 (ConsoleVpu's: the transposed 3x3, the
//               translation accumulated z first)
//   0x8220DD64  lLocalCameraPosFlattened = TransformPoint(that, lCameraPosFlattened), then /= lTrafficExtents
//               (0x8220DD68: times the refined vrefp of 0x8220DCBC / 0x8220DD44, ConsoleVpu::Divide lane by lane)
//   0x8220DD6C..0x8220DD9C  lvfDist = Magnitude(that): vmsum3fp128, the refined vrsqrtefp, 0 for a zero length
//               (ConsoleLength)
//   0x8220DD24  lTrafficExtentAlongY = Abs(lWorldYInTrafficSpace: the inverse's y row) . lTrafficExtents
//   0x8220DDA0  lvfHeight = GetHeightAboveTraffic(that * kvfVehicleCollisionCurveTopScale,
//               that * kvfVehicleCollisionCurveBottomScale, lvfDist)
//   0x8220DDBC  the camera's y = Max(the camera's y, Pos().y + lvfHeight) (vaddfp, vmaxfp, vrlimi128 into the camera
//               as loaded at 0x8220DC50): the camera is lifted onto the roof, never lowered
// ----------------------------------------------------------------------------
void FrustrumCollisionResolver::ResolveVehicleCollision(const Matrix44Affine& lTrafficTransform,
                                                        Vector3 lTrafficExtentsIn, Vector3& lCurrentCameraPos)
{
    VecFloat lvfDistanceSq;        // DWARF :225
    VecFloat lvfMinDistance;       // :226, no use left in ARTIST
    VecFloat lvfTrafficRadiusSq;   // :227
    Vector3  lTrafficAxisUp;       // :228
    Vector3  lTrafficExtents;      // :229

    if (lTrafficTransform.Pos().Y() - lTrafficExtentsIn.Y() - kvfDistBelowCarToIgnoreCollision > lCurrentCameraPos.Y())
    {
        return;
    }

    lvfDistanceSq   = rw::math::vpu::MagnitudeSquared(lTrafficTransform.Pos() - lCurrentCameraPos);
    // The console reads this through Matrix44Affine::GetYColumn (0x8220DC6C..0x8220DC84), which the vendor header does not hold.
    lTrafficAxisUp  = Vector3(lTrafficTransform.Right().Y(), lTrafficTransform.Up().Y(), lTrafficTransform.At().Y());
    lTrafficExtents = lTrafficExtentsIn;
    lTrafficExtents *= (rw::math::vpu::GetVector3_One() - lTrafficAxisUp) * kvfHorizontalExtentsScale + rw::math::vpu::GetVector3_One();
    lvfTrafficRadiusSq = rw::math::vpu::MagnitudeSquared(lTrafficExtents * rw::math::vpu::GetVecFloat_Two());

    if (lvfDistanceSq < lvfTrafficRadiusSq)
    {
        Vector3        lWorldYInTrafficSpace;      // :254
        VecFloat       lTrafficExtentAlongY;       // :255
        Vector3        lSphereToEllipsoid;         // :256, no use left in ARTIST
        Vector3        lClosestSpherePos;          // :257, the same
        Vector3        lCameraPosFlattened;        // :258
        Matrix44Affine lInverseTrafficTransform;   // :259
        Vector3        lLocalCameraPosFlattened;   // :260
        VecFloat       lvfDist;                    // :261
        VecFloat       lvfHeight;                  // :262
        rw::math::vpu::MaskScalar lbAboveCar;      // :263, no use left in ARTIST
        Vector3        lPos;                       // :264

        lPos                      = lCurrentCameraPos;
        lCameraPosFlattened       = lPos;
        lCameraPosFlattened.Y()   = lTrafficTransform.Pos().Y();
        lInverseTrafficTransform  = rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(lTrafficTransform);
        lLocalCameraPosFlattened  = rw::math::vpu::TransformPoint(lCameraPosFlattened, lInverseTrafficTransform);
        lLocalCameraPosFlattened /= lTrafficExtents;
        lvfDist                   = rw::math::vpu::Magnitude(lLocalCameraPosFlattened);
        lWorldYInTrafficSpace     = lInverseTrafficTransform.GetY();
        lTrafficExtentAlongY      = rw::math::vpu::Dot(rw::math::vpu::Abs(lWorldYInTrafficSpace), lTrafficExtents);
        lvfHeight = GetHeightAboveTraffic(lTrafficExtentAlongY * kvfVehicleCollisionCurveTopScale,
                                          lTrafficExtentAlongY * kvfVehicleCollisionCurveBottomScale, lvfDist);
        lPos.Y() = rw::math::vpu::Max(VecFloat(lPos.Y()), lTrafficTransform.Pos().Y() + lvfHeight);
        lCurrentCameraPos = lPos;
    }
}

// ----------------------------------------------------------------------------
// FrustrumCollisionResolver::GetHeightAboveTraffic @0x821F9098 (DWARF BrnCollisionPolicy.cpp:333). r3 = the returned
// VecFloat's slot; v1 = lvfTopCurveFactor, v2 = lvfBottomCurveFactor, v3 = lvfDistanceFromCentre.
//   0x821F90DC..0x821F90E8  lvfClampedDistanceFromCentre = Clamp(lvfDistanceFromCentre, 0, 2): vmaxfp128(0, d) then
//               vminfp(2, that) (2 = vcfsx of vspltisw 2)
//   0x821F90EC  lvfCosDistance = XMVectorCos(that * pi / 2) (vmulfp128 by the splat 0x830180F0; bl 0x821F06B0)
//   0x821F9100  lvfEllipsoidCurveHeight = Max(cos, 0) * lvfTopCurveFactor (vmaxfp128, vmulfp128)
//   0x821F9104  + Min(cos, 0) * lvfBottomCurveFactor (vminfp128, one vmaddfp128): the roof over the vehicle's middle
//               (up to the top factor), falling below zero past its edge (down to minus the bottom factor at 2)
// ----------------------------------------------------------------------------
VecFloat FrustrumCollisionResolver::GetHeightAboveTraffic(VecFloat lvfTopCurveFactor, VecFloat lvfBottomCurveFactor,
                                                          VecFloat lvfDistanceFromCentre)
{
    const VecFloat lvfClampedDistanceFromCentre  = rw::math::vpu::Clamp(lvfDistanceFromCentre, rw::math::vpu::GetVecFloat_Zero(),
                                                                        rw::math::vpu::GetVecFloat_Two());
    const VecFloat lvfCosDistance                = rw::math::vpu::Cos(lvfClampedDistanceFromCentre * CgsCore::KVF_HALF_PI);
    const VecFloat lvfEllipsoidCurveHeight       = rw::math::vpu::Max(lvfCosDistance, rw::math::vpu::GetVecFloat_Zero()) * lvfTopCurveFactor;
    const VecFloat lvfSphereCurveNegativeHeight  = rw::math::vpu::Min(lvfCosDistance, rw::math::vpu::GetVecFloat_Zero()) * lvfBottomCurveFactor;
    return lvfSphereCurveNegativeHeight + lvfEllipsoidCurveHeight;
}

} // namespace Camera
} // namespace BrnDirector
