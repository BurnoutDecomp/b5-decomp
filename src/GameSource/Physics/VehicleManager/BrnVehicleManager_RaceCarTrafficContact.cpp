// =================================================================================================
// GameSource/Physics/VehicleManager/BrnVehicleManager_RaceCarTrafficContact.cpp
//
// Wave T3 round 2, owner B -- THE PLAYER HITS A PHYSICAL TRAFFIC CAR. The race-car-vs-traffic
// branch of the crash-prediction web, from the averager drain down to the four response arms.
//
//   VehicleManager::DoCrashPredictionForRaceCarAndTrafficVehicle    @0x82643D30 (159)
//   VehicleManager::HandleCrashPredictionForRaceCarAndTrafficVehicle @0x82640AB0 ( 93)
//   VehicleManager::HandleRaceCarTrafficCarPotentialContact          @0x8263FA50 (783)
//   VehicleManager::DecideOutcomeOfRaceCarTrafficContact             @0x825C70A0 (305)
//   VehicleManager::ShouldRaceCarCrashOnCarImpact                    @0x825C6FF8 ( 42)
//   VehicleManager::PredictCarCarIntersection                        @0x825C57B0 (565)  landed 2026-09-23
//
// The last named gate here, PredictCarCarIntersection @0x825C57B0, landed 2026-09-23 (crash parity
// G41-D2): the swept-box prediction is real, so the near-miss arm now runs.
// The two race-car-side gates that stood beside it -- InstantTakedown and SetRaceCarCrashing, the
// RACE-CAR side of the outcome (flag bit 0) -- were deleted on 2026-08-25 once the crash-commit
// chain mounted. This round is the TRAFFIC car's reaction; the traffic-side arms (bits 1..3) are
// all live.
//
// HandleRaceCarTrafficCarPotentialContact was an .ida-exports HOLE (dumped by the wave-T3 scout,
// scratchpad .../wave3/scout/holes/0x8263FA50.txt) AND its Hex-Rays output is the degenerate
// "local variable allocation has failed" form. Every step below is read off the ASM.
//
// Reconstructed from the retail binary; declaration shape from the recovered type information.
//
// THE OUTCOME FLAGS. DecideOutcomeOfRaceCarTrafficContact writes one word whose bits the
// handler dispatches on; the console's own assert at BrnVehicleManager.cpp:7836 names the mask:
//     ( ( ( lxImpactResponseFlags & E_RCTIR_TRAFFIC_MASK ) - 1 )
//         & ( lxImpactResponseFlags & E_RCTIR_TRAFFIC_MASK ) ) == 0
// i.e. AT MOST ONE traffic-side bit may be set. The asm computes that mask as 0x1E.
//
// RECOVERED CONSTANTS (dyn-init .data splats -- ZERO in the image, taken from their static-init
//    thunks at 0x82C5BB88..0x82C5BD30 instead):
//     unk_82FB8270 = splat(flt_82004F5C) = 30.0f    the slam-vs-check magnitude threshold
//     unk_82FB8350 = splat(flt_82019638) = 5000.0f  the other-body mass clamp
//     unk_82FB7FD0 = splat(flt_82013A78) = 0.85f    PredictCarCarIntersection's box shrink
//     unk_82FBA330 = splat(flt_82004014) = 0.1f     the front-corner clip epsilon (lazy-inited
//                                                   in-place by this very function)
//     BrnTraffic::5000.0f @0x82F2FFF0 = 5000.0f
//
// unk_8300D01C IS GENUINELY ZERO, and that is load-bearing. It is the damping factor handed
// to ExternalPhysicsBody::DampenAngularVelocity after a CHECK or a SLAM. It has exactly ONE xref
// in the whole image -- this read -- so nothing ever writes it (its neighbours at 0x8300D000 /
// 0x8300D010 / 0x8300D018 belong to BrnTraffic's Logger + DebugComponent block, which is what it
// is: an unwired debug tunable). DampenAngularVelocity computes pow(damping, dt*60), and
// pow(0, x>0) == 0, so on the SHIPPED build a check/slam ZEROES the race car's angular velocity.
// That is the reconstruction, not an approximation of one.
// =================================================================================================

#include "GameSource/Physics/VehicleManager/BrnVehicleManagerConstants.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleManager.h"
#include <xboxmath.h>   // XMVectorPow (DampenAngularVelocity)
#include "GameSource/Physics/VehicleManager/BrnPotentialContactAverager.h"
#include "GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnSimpleVehiclePhysics.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/RaceCarPhysics.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehicleAttribs.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"   // GetVehicleSpecies
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficTweakConstants.h"   // KF_VEHICLE_POST_CHECK_ANGULAR_DAMPING
#include "GameSource/GameState/BrnGameEvents.h"                                    // TrafficCheckingEvent
#include "GameSource/World/BrnEntityTypes.h"                                       // BrnWorld::EEntityTypeID
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "vendor/renderware/collision/CollisionVolume.hpp"   // rw::collision::BoxVolume (PredictCarCarIntersection)
#include "vendor/renderware/collision/GPInstance.hpp"        // rw::collision::PrimitivePairIntersect(+Result)
#include "rw/rwcore_structs.h"                               // rw::Resource (BoxVolume::Initialize's first argument)
#include "rw/math/vpu/vector3_operation.h"                   // rw::math::vpu::{Add, Mult, Subtract, Cross}
#include "rw/math/vpu/matrix44affine_operation.h"            // rw::math::vpu::OrthoNormalize3x3
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

#include <cstdlib>   // getenv (BRN_TRAFFIC_DIAG)
#include <cmath>     // sqrtf / fabsf
#define CGS_ARTIST_BRNVEHICLEMANAGER_RACECARTRAFFICCONTACT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/BrnVehicleManager.cpp"
#define CGS_ARTIST_BRNVEHICLEMANAGERRACECARTRAFFICCONTACT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/BrnVehicleManager.cpp"

namespace BrnPhysics
{
namespace Vehicle
{
namespace
{

    // unk_82FB8270 (KVF_SPEED_CHANGE_TO_ALLOW_CHECK_TRAFFIC, BrnVehicleManager.cpp:8050) -- above this the contact is a CHECK,
    // below it a SLAM. unk_82FB8350 (KVF_MAX_MASS_FOR_CHECK_TRAFFIC_CALC, :8020) -- ShouldRaceCarCrashOnCarImpact clamps the
    // other body's mass to it.

    // BrnTraffic::5000.0f @0x82F2FFF0 (.rdata, read directly).

    // unk_82FBA330 <- flt_82004014. HandleRaceCarTrafficCarPotentialContact lazily splats this
    // itself the first time the front-corner test runs (the dword_82FBA340 bit-0 latch); on the
    // host that latch is just a constant.

    // unk_8300D01C -- see the banner. Zero on the shipped build.

    // flt_82002138 -- the shared "is this normal unit length" tolerance.

    // flt_82001C98 -- SetTrafficVehicleChecked's own re-check window is one second.

    inline f32 Dot3(const Vector3& lrA, const Vector3& lrB)
    {
        return rw::math::vpu::Dot(lrA, lrB);
    }
}

// -------------------------------------------------------------------------------------------
// ShouldRaceCarCrashOnCarImpact  @0x825C6FF8 (42)  -- a register-only leaf, no frame.
//
//     (impactSpeed * min(5000, otherMass) / victimMass) * mafVulnerabilityFactor[victim]
//         >  attribs->mCollisionAttribs.GetCrashSpeedMPS() * scale
//
// The reciprocal is a vrefp estimate plus TWO Newton steps (0x825C702C/0x825C707C/0x825C7084);
// reproduced as a plain divide. The `lfsx f0, r8, r3` at 0x825C7044 is
// `*(f32*)(this + 4*(victim + 42944))` == mafVulnerabilityFactor[victim] (+171776), reached by
// name. The attribs slot is the one BrnSimpleVehiclePhysics.h's CollisionAttribs banner already
// names as "Breaker's inlined Race crash test @0x825C7054..60".
// -------------------------------------------------------------------------------------------
bool VehicleManager::ShouldRaceCarCrashOnCarImpact(EActiveRaceCarIndex leVictimActiveRaceCarIndex,
                                                   const RaceCarPhysics* lpVictim,
                                                   const SimpleVehiclePhysics* lpOtherBody,
                                                   VecFloat lvfImpactSpeed, VecFloat lvfScale) const
{
    return lvfImpactSpeed * rw::math::vpu::Min(KVF_MAX_MASS_FOR_CHECK_TRAFFIC_CALC, lpOtherBody->GetMass()) / lpVictim->GetMass()
             * mafVulnerabilityFactor[static_cast<s32>(leVictimActiveRaceCarIndex)]
         > lpVictim->GetAttribs()->mCollisionAttribs.GetCrashSpeedMPS() * lvfScale;
}

// -------------------------------------------------------------------------------------------
// PredictCarCarIntersection  @0x825C57B0 (565)
//
// ⭐ LANDED 2026-09-23 (crash parity, G41-D2). Until now this was a GATE that returned true, so
// every race-car/traffic potential contact the scene manager reported became a SLAM / CHECK /
// CRASH, the near-miss arm (TestForNearMissFreakOut, whose ONLY xref is the caller's false arm)
// never ran, and traffic/traffic pairs the console drops became crashes. Its stated blocker --
// "rw::collision::PrimitivePairIntersect @0x82BAC130 has no declaration" -- had gone stale: the
// entry point is declared in GPInstance.hpp and bodied in PrimitiveIntersect.cpp, and
// BoxVolume::Initialize @0x82BAA188 is homed in BoxVolume.cpp.
//
// Transcribed from the asm, in order:
//   0x825C57F4..0x825C5808  memo hit (A == cachedA && B == cachedB): assert the cached normal is
//                           unit length (:0x1835) and return the cached result (lbzx +172424).
//   0x825C5924..0x825C5938  the same for the swapped order (:0x183C).
//   0x825C5A54..0x825C5B68  one rounded box per body over its mDeformableAABB (+0x6D0/+0x6E0):
//                               half = (max - min) * 0.5          (0.5 = vcsxwfp128 of splat 1)
//                               r    = half.x - half.x * 0.85     (unk_82FB7FD0, see below)
//                               dims = half - r ;  dims.x -= r    (vrlimi128 mask 8: x lane only)
//                           over an rw::Resource staged on the stack (five words zeroed, word 0 =
//                           a static block) -> BoxVolume::Initialize(resource, dims).
//                           So the box keeps its full length and height but is 15% narrower
//                           (0.7*half.x core + r of rounding): a graze in the outer 15% of the
//                           width does not count.
//   0x825C5B6C..0x825C5D1C  each box: transform rows 0..2 identity, row 3 = (min + max) * 0.5,
//                           fatness (+0x50) = r.
//   0x825C5D20..0x825C5DA0  body A's pose one step ahead: pos' = v*dt + pos (vmaddfp), each
//                           rotation row' = row - cross(row, w*dt) (the permwi 0x63 idiom), then
//                           OrthoNormalize3x3 and all four rows copied back. The same integrator
//                           as ExternalPhysicsBody::IntegrateTransform @0x825A7930.
//   0x825C5DA4..0x825C5EAC  the same for body B.
//   0x825C5F00/0x825C5F04   the memo pair is written BEFORE the query.
//   0x825C5F0C              PrimitivePairIntersect(result, boxA, mtxA, boxB, mtxB, f1 = 0.0
//                           (flt_82001CC0), r9 = NULL sepDir); r8 is the slot the f32 eats.
//   0x825C5F10..0x825C5F24  hit = ret != 0 && !(result.distance (+0x4F0) > 0.0) -- fcmpu/bgt, so
//                           a NaN distance counts as a hit.
//   0x825C5F48..0x825C6060  hit: store result.normal (+0x4C0) into the memo normal FIRST, assert
//                           it is unit length (:0x18A8), store 1, return 1.
//   0x825C5F34..0x825C5F44  miss: store 0, return 0 (the memo normal is left alone).
//
// THE MEMO IDENTITY (host representation, stated because it is not the console's spelling). The
// DWARF types mpCachedCarA/B `const SimpleVehiclePhysics*`; the tree keeps them as the console's
// two u32 words so the 16-aligned normal behind them keeps its asm-proven +172432 seat (see the
// header). Every body this function is handed lives INSIDE this VehicleManager -- the race cars
// in maRaceCarVehicles and the traffic cars in mPhysicalTrafficManager.maFullTrafficPhysics, the
// only two callers' sources -- so the body's byte offset from `this` is a lossless 32-bit
// identity, and 0 (the NULL both Construct and DoCrashPrediction's per-frame reset write) can
// never name a body. The range check below is the proof obligation, not console behaviour.
// -------------------------------------------------------------------------------------------
// The two boxes the prediction builds in place each time (ARTIST 0x82FB7980 for car A, 0x82FB7CF0 for car B).
CGS_ALIGN(16) u8 gau8PredictionBoxA[sizeof(rw::collision::BoxVolume)];
CGS_ALIGN(16) u8 gau8PredictionBoxB[sizeof(rw::collision::BoxVolume)];

bool VehicleManager::PredictCarCarIntersection(const SimpleVehiclePhysics* lpCarA,
                                               const SimpleVehiclePhysics* lpCarB,
                                               f32 lfTimestep)
{
    using rw::math::vpu::Cross;
    using rw::math::vpu::GetVecFloat_Half;
    using rw::math::vpu::GetVecFloat_One;
    using rw::math::vpu::IsSimilar;
    using rw::math::vpu::Magnitude;

    // The pair tested last, either way round. 0.01 is read at 0x82002138.
    if (lpCarA == mpCachedCarA && lpCarB == mpCachedCarB)
    {
        CGS_ASSERT_STREAM_AT(IsSimilar(Magnitude(mCachedCarCarPredictionNormal), GetVecFloat_One(), 0.01f),
                             "Bad cached normal in PredictCarCarIntersection: " << mCachedCarCarPredictionNormal,
                             CGS_ARTIST_BRNVEHICLEMANAGER_RACECARTRAFFICCONTACT_FILE, 6197);
        return mbCachedCarCarPredictionResult;
    }
    if (lpCarA == mpCachedCarB && lpCarB == mpCachedCarA)
    {
        CGS_ASSERT_STREAM_AT(IsSimilar(Magnitude(mCachedCarCarPredictionNormal), GetVecFloat_One(), 0.01f),
                             "Bad cached normal in PredictCarCarIntersection: " << mCachedCarCarPredictionNormal,
                             CGS_ARTIST_BRNVEHICLEMANAGER_RACECARTRAFFICCONTACT_FILE, 6204);
        return mbCachedCarCarPredictionResult;
    }

    const CgsGeometric::AxisAlignedBox& lCarABB = lpCarA->GetDeformableAABB();   // DWARF :6200
    const CgsGeometric::AxisAlignedBox& lCarBBB = lpCarB->GetDeformableAABB();   // :6201

    // The scale's shortfall on the half width is the box's rounding radius, and the width loses it twice.
    Vector3  lCarADims       = (lCarABB.mMax - lCarABB.mMin) * GetVecFloat_Half();       // :6204
    VecFloat lvfCarAFatness  = lCarADims.X() - lCarADims.X() * KVF_CAR_SCALE;            // :6205
    lCarADims = lCarADims - lvfCarAFatness;
    lCarADims.SetX(lCarADims.X() - lvfCarAFatness);
    Vector3  lCarBDims       = (lCarBBB.mMax - lCarBBB.mMin) * GetVecFloat_Half();       // :6208
    VecFloat lvfCarBFatness  = lCarBDims.X() - lCarBDims.X() * KVF_CAR_SCALE;            // :6209
    lCarBDims = lCarBDims - lvfCarBFatness;
    lCarBDims.SetX(lCarBDims.X() - lvfCarBFatness);

    rw::collision::BoxVolume* lpRaceCarAVolume = rw::collision::BoxVolume::Initialize(rw::Resource(gau8PredictionBoxA), lCarADims);   // :6213
    rw::collision::BoxVolume* lpRaceCarBVolume = rw::collision::BoxVolume::Initialize(rw::Resource(gau8PredictionBoxB), lCarBDims);   // :6215

    lpRaceCarAVolume->mTransform.SetIdentity();
    lpRaceCarAVolume->mTransform.wAxis = (lCarABB.mMax + lCarABB.mMin) * GetVecFloat_Half();
    lpRaceCarBVolume->mTransform.SetIdentity();
    lpRaceCarBVolume->mTransform.wAxis = (lCarBBB.mMax + lCarBBB.mMin) * GetVecFloat_Half();
    lpRaceCarAVolume->SetRadius(lvfCarAFatness);
    lpRaceCarBVolume->SetRadius(lvfCarBFatness);

    rw::collision::PrimitivePairIntersectResult lResult;   // :6224
    Matrix44Affine lCarATrans;                             // :6226
    Matrix44Affine lCarBTrans;                             // :6227
    Vector3        lTimedAngularVelocity;                  // :6228

    // Each car's transform at the end of the step.
    lCarATrans = lpCarA->GetTransform();
    lCarATrans.wAxis += lpCarA->GetLinearVelocity() * lfTimestep;
    lTimedAngularVelocity = lpCarA->GetAngularVelocity() * lfTimestep;
    lCarATrans.zAxis -= Cross(lCarATrans.zAxis, lTimedAngularVelocity);
    lCarATrans.yAxis -= Cross(lCarATrans.yAxis, lTimedAngularVelocity);
    lCarATrans.xAxis -= Cross(lCarATrans.xAxis, lTimedAngularVelocity);
    lCarATrans = rw::math::vpu::OrthoNormalize3x3(lCarATrans);

    lCarBTrans = lpCarB->GetTransform();
    lCarBTrans.wAxis += lpCarB->GetLinearVelocity() * lfTimestep;
    lTimedAngularVelocity = lpCarB->GetAngularVelocity() * lfTimestep;
    lCarBTrans.zAxis -= Cross(lCarBTrans.zAxis, lTimedAngularVelocity);
    lCarBTrans.yAxis -= Cross(lCarBTrans.yAxis, lTimedAngularVelocity);
    lCarBTrans.xAxis -= Cross(lCarBTrans.xAxis, lTimedAngularVelocity);
    lCarBTrans = rw::math::vpu::OrthoNormalize3x3(lCarBTrans);

    mpCachedCarA = lpCarA;
    mpCachedCarB = lpCarB;

    bool lbIntersection = false;                           // :6267
    // The console tests the result unsigned (`cmplwi cr6, r3, 0`, 0x825C5F10), as CgsOverlapCullingModule.cpp's caller does.
    if (static_cast<u32>(rw::collision::PrimitivePairIntersect(lResult, lpRaceCarAVolume, &lCarATrans,
                                                               lpRaceCarBVolume, &lCarBTrans, 0.0f, 0)) != 0
        && lResult.distance <= 0.0f)
    {
        lbIntersection = true;
    }
    if (!lbIntersection)
    {
        mbCachedCarCarPredictionResult = false;
        return false;
    }

    mCachedCarCarPredictionNormal = lResult.normal;
    CGS_ASSERT_STREAM_AT(IsSimilar(Magnitude(mCachedCarCarPredictionNormal), GetVecFloat_One(), 0.01f),
                         "Bad calculated normal in PredictCarCarIntersection: " << mCachedCarCarPredictionNormal,
                         CGS_ARTIST_BRNVEHICLEMANAGER_RACECARTRAFFICCONTACT_FILE, 6312);
    mbCachedCarCarPredictionResult = true;
    return true;
}

// -------------------------------------------------------------------------------------------
// DecideOutcomeOfRaceCarTrafficContact  @0x825C70A0 (305)
//
// The classifier. Register roles read off the prologue: r4/r5 the two indices, v1 the contact
// normal, v2 the point on the race car, v3 the point on the traffic car (v2/v3 are accepted and
// DEAD in the console body -- no VMX register other than v125 == v1 is ever read), r6 the
// VecFloat slam-magnitude out, r7 the flags out.
//
// Ladder, in asm order:
//   0x825C7180  "Bad normal in DecideOutcomeOfRaceCarTrafficContact" + the NULL-out assert
//   0x825C7238  both outs cleared
//   0x825C7258  maeRaceCarTypes[raceCar] classified PLAYER(0) / NETWORK(2)
//   0x825C727C  BrnTraffic::GetVehicleSpecies on the traffic car's GLOBAL index -> is it a TRAILER
//   0x825C7294  the RACE CAR already crashing -> E_RCTIR_CRASH_TRAFFIC and out
//   0x825C72DC  the traffic car ALREADY has a check owner:
//                 player / self / network  -> nothing at all
//                 otherwise                -> CRASH_RACECAR | CRASH_TRAFFIC
//   0x825C7328  can it be checked at all: not a trailer AND lighter than
//               BrnTraffic::5000.0f
//   0x825C7374  the impact speed: |dot(trafficVel - raceCarVel, normal flattened against the race
//               car's up axis)|
//   0x825C73CC  the crash test, skipped entirely for a NETWORK car
//   0x825C744C  outcomes
// -------------------------------------------------------------------------------------------
} // namespace Vehicle
} // namespace BrnPhysics

// Defined with the other traffic tweak constants (BrnTrafficDebugComponent.cpp; DWARF BrnTrafficTweakConstants.cpp:30).
namespace BrnTraffic { extern f32 KF_MAX_MASS_FOR_TRAFFIC_CHECKING; }   // 0x82F2FFF0, 5000.0

namespace BrnPhysics
{
namespace Vehicle
{

void VehicleManager::DecideOutcomeOfRaceCarTrafficContact(u16 luActiveRaceCarIndex,
                                                          u16 lu16TrafficCarIndex,
                                                          Vector3 lContactNormal,
                                                          Vector3 lPointOnRaceCar,
                                                          Vector3 lPointOnTraffic,
                                                          VecFloat* lpTrafficSlamMagnitude,
                                                          u32* lpxOutResponseFlags)
{
    using rw::math::vpu::GetVecFloat_Half;
    using rw::math::vpu::GetVecFloat_One;
    using rw::math::vpu::GetVecFloat_Zero;

    EActiveRaceCarIndex leActiveRaceCarIndex = static_cast<EActiveRaceCarIndex>(luActiveRaceCarIndex);   // DWARF :8061

    CGS_ASSERT_STREAM_AT(rw::math::vpu::IsSimilar(rw::math::vpu::Magnitude(lContactNormal), GetVecFloat_One(), 0.01f),
                         "Bad normal in DecideOutcomeOfRaceCarTrafficContact: " << lContactNormal,
                         CGS_ARTIST_BRNVEHICLEMANAGER_RACECARTRAFFICCONTACT_FILE, 8072);

    bool                      lbRaceCarIsPlayer;        // :8075
    bool                      lbRaceCarIsNetwork;       // :8076
    CgsSceneManager::EntityId lTrafficGlobalEntityId;   // :8078

    CGS_ASSERT_AT(lpxOutResponseFlags != 0, "lpxOutResponseFlags != NULL", CGS_ARTIST_BRNVEHICLEMANAGER_RACECARTRAFFICCONTACT_FILE, 8079);
    *lpxOutResponseFlags    = 0;
    *lpTrafficSlamMagnitude = GetVecFloat_Zero();

    lbRaceCarIsPlayer      = (maeRaceCarTypes[leActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_PLAYER);
    lbRaceCarIsNetwork     = (maeRaceCarTypes[leActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_NETWORK);
    lTrafficGlobalEntityId = mPhysicalTrafficManager.GetGlobalTrafficEntityId(lu16TrafficCarIndex);
    bool lbVehicleIsTrailer = (BrnTraffic::GetVehicleSpecies(lTrafficGlobalEntityId.GetEntityIndex())
                                   == BrnTraffic::Vehicle::E_SPECIES_TRAILER);                                 // :8082

    // The race car is already crashing: the traffic car just crashes too.
    if (maRaceCarVehicles[leActiveRaceCarIndex].IsCrashing())
    {
        *lpxOutResponseFlags = KU_RCTIR_CRASH_TRAFFIC;
        return;
    }

    const PhysicalTrafficVehicle* lpTrafficVehicle = mPhysicalTrafficManager.GetTrafficVehicle(lu16TrafficCarIndex);   // :8094
    const SimpleVehiclePhysics*   lpTrafficPhysics = lpTrafficVehicle->GetPhysics();                                   // :8097
    const RaceCarPhysics*         lpRaceCarPhysics = &maRaceCarVehicles[leActiveRaceCarIndex];                         // :8099

    if (lpTrafficVehicle->HasBeenChecked())
    {
        if (!lbRaceCarIsPlayer && lpTrafficVehicle->GetCheckOwner() != leActiveRaceCarIndex && !lbRaceCarIsNetwork)
        {
            *lpxOutResponseFlags = KU_RCTIR_CRASH_RACECAR | KU_RCTIR_CRASH_TRAFFIC;
        }
        return;
    }

    bool lbVehicleIsLight       = !lbVehicleIsTrailer && lpTrafficPhysics->GetMass() < BrnTraffic::KF_MAX_MASS_FOR_TRAFFIC_CHECKING;   // :8065
    bool lbVehicleIsReallyHeavy = !lbVehicleIsLight;                                                            // :8066

    // The closing speed along the contact normal with the race car's up component taken out of it.
    Matrix44Affine lRaceCarTransform = lpRaceCarPhysics->GetTransform();      // :8132
    Matrix44Affine lTrafficTransform = lpTrafficPhysics->GetTransform();      // :8133
    Vector3        lRaceCarVel       = lpRaceCarPhysics->GetLinearVelocity();   // :8134
    Vector3        lTrafficVel       = lpTrafficPhysics->GetLinearVelocity();   // :8135
    Vector3        lZeroYNormal      = lContactNormal - lRaceCarTransform.Up() * rw::math::vpu::Dot(lContactNormal, lRaceCarTransform.Up());   // :8136
    Vector3        lRelativeVel      = lTrafficVel - lRaceCarVel;               // :8137
    VecFloat       lvfClosingSpeed   = rw::math::vpu::Abs(rw::math::vpu::Dot(lRelativeVel, lZeroYNormal));   // :8138
    bool           lbRaceCarCouldCrash = false;                                 // :8150

    if (!lbRaceCarIsNetwork)
    {
        VecFloat lvfStrengthScale;   // :8153
        if (!lpTrafficPhysics->IsCrashing())
        {
            // Both facings map to [0.5, 1], the traffic car's speed (a quarter of it, in m/s) to [0, 1]; the shortfall is cubed.
            VecFloat lvfZDot = rw::math::vpu::Dot(lRaceCarTransform.At(), lTrafficTransform.At());               // :8157
            VecFloat lvfTrafficSpeedScale = rw::math::vpu::Clamp(lpTrafficPhysics->GetSpeed() * GetVecFloat_Half() * GetVecFloat_Half(),
                                                                 GetVecFloat_Zero(), GetVecFloat_One());         // :8158
            lvfZDot = (lvfZDot + GetVecFloat_One()) * (GetVecFloat_Half() * GetVecFloat_Half()) + GetVecFloat_Half();
            lvfStrengthScale = (GetVecFloat_One() - lvfZDot) * (GetVecFloat_One() - lvfTrafficSpeedScale) + lvfZDot;
            lvfStrengthScale = GetVecFloat_One() - lvfStrengthScale;
            lvfStrengthScale = lvfStrengthScale * lvfStrengthScale * lvfStrengthScale;
            lvfStrengthScale = GetVecFloat_One() - lvfStrengthScale;
        }
        else
        {
            lvfStrengthScale = GetVecFloat_One();
        }
        lbRaceCarCouldCrash = ShouldRaceCarCrashOnCarImpact(leActiveRaceCarIndex, lpRaceCarPhysics, lpTrafficPhysics,
                                                            lvfClosingSpeed, lvfStrengthScale);
    }

    // The traffic car is already crashing: the race car alone goes.
    if (lpTrafficPhysics->IsCrashing() && lbRaceCarCouldCrash)
    {
        *lpxOutResponseFlags = KU_RCTIR_CRASH_RACECAR;
        return;
    }
    // A trailer hit hard enough is a mutual crash.
    if (lbVehicleIsTrailer && lbRaceCarCouldCrash)
    {
        *lpxOutResponseFlags = KU_RCTIR_CRASH_RACECAR | KU_RCTIR_CRASH_TRAFFIC;
        return;
    }

    if (lbRaceCarCouldCrash)
    {
        *lpxOutResponseFlags = KU_RCTIR_CRASH_RACECAR | KU_RCTIR_CRASH_TRAFFIC;
    }
    else
    {
        VecFloat lvfTrafficSpeedChange = lvfClosingSpeed * lpRaceCarPhysics->GetMass() / lpTrafficPhysics->GetMass();   // :8223
        *lpTrafficSlamMagnitude = lvfTrafficSpeedChange;
        *lpxOutResponseFlags = (lvfTrafficSpeedChange > KVF_SPEED_CHANGE_TO_ALLOW_CHECK_TRAFFIC) ? KU_RCTIR_CHECK_TRAFFIC
                                                                                                : KU_RCTIR_SLAM_TRAFFIC;
    }

    // A trailer, a cab or a heavy vehicle can be neither slammed nor checked.
    if (lbVehicleIsTrailer
        || lpTrafficVehicle->meArticulatedVehicleType == PhysicalTrafficVehicle::E_ARTICULATE_VEHICLE_CAB
        || lbVehicleIsReallyHeavy)
    {
        *lpxOutResponseFlags &= ~(KU_RCTIR_SLAM_TRAFFIC | KU_RCTIR_CHECK_TRAFFIC);
    }
    // A network car never crashes locally.
    if (lbRaceCarIsNetwork)
    {
        *lpxOutResponseFlags &= ~KU_RCTIR_CRASH_RACECAR;
    }
}

// @0x8263FA50 (DWARF BrnVehicleManager.cpp:7737). Decides what a race car and a traffic car do to each other: a near miss, a check or slam
// that sends the traffic car off, or a crash of either.
void VehicleManager::HandleRaceCarTrafficCarPotentialContact(
    CgsSceneManager::SceneManagerIO::PotentialContact lContact,
    BrnPhysics::Vehicle::VehicleOutputRequestInterface* lpRequestOutputInterface,
    BrnPhysics::Vehicle::VehicleOutputInterface* lpVehicleOutputInterface,
    VehicleManagerOutputInterface* lpManagerOutputInterface,
    BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface,
    f32 lfTimestep)
{
    CgsSceneManager::EntityId lRaceCarEntityID;                                                    // :7742
    CgsSceneManager::EntityId lTrafficEntityID;
    Vector3 lPointOnRaceCar;
    Vector3 lPointOnTraffic;
    VecFloat lvfSlamMagnitude;
    u16 leActiveRaceCarIndex;
    u16 lu16TrafficCarIndex;

    if (lContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)  // :7750
    {
        lContact.SwapEntityOrder();
    }

    lRaceCarEntityID = lContact.muVolumeInstanceIdA.GetEntityId();
    lTrafficEntityID = lContact.muVolumeInstanceIdB.GetEntityId();
    lPointOnRaceCar = lContact.mPointOnA;
    lPointOnTraffic = lContact.mPointOnB;

    CgsSceneManager::EntityId lPhysTrafficId;                                                      // :7758
    CgsSceneManager::EntityId lPhysRaceCarId;
    if (!mPhysicalTrafficManager.GetPhysicsEntityIDFromGlobalEntityID_Safe(lTrafficEntityID, &lPhysTrafficId))
    {
        return;
    }
    lPhysRaceCarId = GetPhysicsEntityIDFromGlobalEntityID(lRaceCarEntityID);

    RaceCarPhysics* lpRaceCar = &maRaceCarVehicles[lPhysRaceCarId.GetEntityIndex()];               // :7767
    const PhysicalTrafficVehicle* lpTrafficVehicle =
        mPhysicalTrafficManager.GetTrafficVehicle(lPhysTrafficId.GetEntityIndex());
    const SimpleVehiclePhysics* lpTrafficPhysics = lpTrafficVehicle->GetPhysics();

    if (!lpRaceCar->IsPlayerVehicleInShowtime()                                                    // :7778
        && !PredictCarCarIntersection(lpTrafficVehicle->GetPhysics(), lpRaceCar, lfTimestep))
    {
        mPhysicalTrafficManager.TestForNearMissFreakOut(lContact, lPhysTrafficId, lPhysRaceCarId, lpRaceCar, lpManagerOutputInterface,
                                                        lpVehicleOutputInterface, lpDeformationInterface);   // :7793
        return;
    }

    leActiveRaceCarIndex = lPhysRaceCarId.GetEntityIndex();                                        // :7798
    lu16TrafficCarIndex = lPhysTrafficId.GetEntityIndex();

    CGS_ASSERT_AT(lRaceCarEntityID.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR,
                  "lRaceCarEntityID.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR", CGS_ARTIST_BRNVEHICLEMANAGER_RACECARTRAFFICCONTACT_FILE, 7813);
    CGS_ASSERT_AT(lTrafficEntityID.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE,
                  "lTrafficEntityID.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_BRNVEHICLEMANAGER_RACECARTRAFFICCONTACT_FILE, 7814);

    u32 lxImpactResponseFlags = 0;                                                                 // :7807

    mDebugComponent.RecordRaceCarTrafficContact(&lContact, leActiveRaceCarIndex, lPhysTrafficId.GetEntityIndex());   // :7814

    DecideOutcomeOfRaceCarTrafficContact(leActiveRaceCarIndex, lu16TrafficCarIndex, lContact.mNormal, lPointOnRaceCar, lPointOnTraffic,
                                         &lvfSlamMagnitude, &lxImpactResponseFlags);               // :7824

    CGS_ASSERT_AT(( ( ( lxImpactResponseFlags & KU_RCTIR_TRAFFIC_MASK ) - 1 ) & ( lxImpactResponseFlags & KU_RCTIR_TRAFFIC_MASK ) ) == 0,
                  "( ( ( lxImpactResponseFlags & E_RCTIR_TRAFFIC_MASK ) - 1 ) "
                  "& ( lxImpactResponseFlags & E_RCTIR_TRAFFIC_MASK ) ) == 0", CGS_ARTIST_BRNVEHICLEMANAGER_RACECARTRAFFICCONTACT_FILE, 7836);

    bool lbRaceCarIsPlayer = maeRaceCarTypes[leActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_PLAYER;   // :7830
    if ((lxImpactResponseFlags & KU_RCTIR_CHECK_TRAFFIC) && lbRaceCarIsPlayer)
    {
        BrnGameState::GameStateModuleIO::TrafficCheckingEvent lEvent;                              // :7833
        lEvent.muVehicleIndex = lTrafficEntityID.GetEntityIndex();
        lpVehicleOutputInterface->GetGameEventQueue()->AddEvent(&lEvent, BrnGameState::GameStateModuleIO::E_EVENT_TRAFFIC_CHECKING, sizeof(lEvent));
    }

    if (lxImpactResponseFlags & KU_RCTIR_CRASH_TRAFFIC)                                            // :7838
    {
        mPhysicalTrafficManager.SetTrafficVehicleCrashing(lPhysTrafficId, lPhysRaceCarId, lpManagerOutputInterface,
                                                          lpVehicleOutputInterface, lpDeformationInterface);
    }
    else if (lxImpactResponseFlags & KU_RCTIR_CHECK_TRAFFIC)                                       // :7847
    {
        mPhysicalTrafficManager.SetTrafficVehicleChecked(lPhysTrafficId, lPhysRaceCarId, lpRaceCar, lpManagerOutputInterface,
                                                         lpVehicleOutputInterface, lpDeformationInterface, lPointOnTraffic);
        lpRaceCar->DampenAngularVelocity(BrnTraffic::KF_VEHICLE_POST_CHECK_ANGULAR_DAMPING, lfTimestep);
    }
    else if (lxImpactResponseFlags & KU_RCTIR_SLAM_TRAFFIC)                                        // :7876
    {
        mPhysicalTrafficManager.SetTrafficVehicleSlammed(lPhysTrafficId, lPhysRaceCarId, lpRaceCar, lpManagerOutputInterface,
                                                         lpVehicleOutputInterface, lpDeformationInterface, lPointOnTraffic, lvfSlamMagnitude);
        lpRaceCar->DampenAngularVelocity(BrnTraffic::KF_VEHICLE_POST_CHECK_ANGULAR_DAMPING, lfTimestep);
    }

    if (lxImpactResponseFlags & KU_RCTIR_CRASH_RACECAR)                                            // :7892
    {
        CGS_ASSERT_AT((lxImpactResponseFlags & KU_RCTIR_CRASH_TRAFFIC) == 0 || lpTrafficPhysics->IsCrashing(),
                      "(lxImpactResponseFlags & E_RCTIR_CRASH_TRAFFIC) == 0 || lpTrafficPhysics->IsCrashing()", CGS_ARTIST_BRNVEHICLEMANAGER_RACECARTRAFFICCONTACT_FILE, 7904);

        bool lbCrashedByChecking = false;                                                          // :7897

        // A traffic car the player has just checked into this one counts as the player's takedown.
        if (lpTrafficVehicle->HasBeenChecked()                                                     // :7900
            && lpTrafficVehicle->GetTimeSinceChecked() < KF_MAX_TRAFFIC_CHECK_TO_TAKEDOWN_TIME
            && lpTrafficVehicle->GetCheckOwner() != leActiveRaceCarIndex
            && maeRaceCarTypes[lpTrafficVehicle->GetCheckOwner()] == BrnWorld::E_RACE_CAR_TYPE_PLAYER)
        {
            Matrix44Affine lCheckerTransform = maRaceCarVehicles[lpTrafficVehicle->GetCheckOwner()].GetTransform();   // :7906
            Vector3 lJoiningVector = lpTrafficPhysics->GetTransform().wAxis - lCheckerTransform.wAxis;
            VecFloat lvfCosAngleToTraffic = rw::math::vpu::Dot(lJoiningVector, lCheckerTransform.zAxis);

            if (lvfCosAngleToTraffic > -rw::math::vpu::GetVecFloat_Half() * rw::math::vpu::GetVecFloat_Half())        // :7915
            {
                InstantTakedown(lRaceCarEntityID, maRaceCarHandlingBodyIDs[lpTrafficVehicle->GetCheckOwner()].GetEntityId(), lContact.mNormal,
                                lPointOnRaceCar, KF_TRAFFIC_CHECK_TAKEDOWN_NORMAL_STRESS, lpRequestOutputInterface, lpManagerOutputInterface,
                                lpVehicleOutputInterface, lpDeformationInterface, BrnGameState::E_TAKEDOWN_TRAFFIC_CHECK);   // :7927
                lbCrashedByChecking = true;
            }
        }

        if (!lbCrashedByChecking)
        {
            SetRaceCarCrashing(lPhysRaceCarId, lPhysTrafficId, -lContact.mNormal, lPointOnRaceCar, lpRequestOutputInterface,
                               lpManagerOutputInterface, lpVehicleOutputInterface, lpDeformationInterface, BrnGameState::E_TAKEDOWN_NONE);   // :7946
        }

        // Corner against corner spins the player's car away too fast for slow motion.
        if (lRaceCarEntityID.GetEntityIndex() == mePlayerActiveRaceCarIndex)                       // :7952
        {
            static const VecFloat KVF_CORNER_IMPACT_THRESHOLD(0.1f);                               // :7954  0x82004014 -> 0x82FBA330
            Matrix44Affine lCarTransform = lpRaceCar->GetTransform();
            VecFloat lvfXDist;
            VecFloat lvfZDist;
            Vector3 lWorldOffset = lPointOnTraffic - lCarTransform.wAxis;
            const CgsGeometric::AxisAlignedBox& lCarAABB = lpRaceCar->GetDeformableAABB();

            lvfZDist = rw::math::vpu::Dot(lWorldOffset, lCarTransform.zAxis);
            lvfXDist = rw::math::vpu::Dot(lWorldOffset, lCarTransform.xAxis);

            if (lvfZDist > lCarAABB.GetMax().Z() - KVF_CORNER_IMPACT_THRESHOLD                         // :7965
                && (lvfXDist > lCarAABB.GetMax().X() - KVF_CORNER_IMPACT_THRESHOLD || lvfXDist < lCarAABB.GetMin().X() + KVF_CORNER_IMPACT_THRESHOLD))
            {
                const CgsGeometric::AxisAlignedBox& lTrafficAABB = lpTrafficPhysics->GetDeformableAABB();   // :7974

                lCarTransform = lpTrafficPhysics->GetTransform();
                lWorldOffset = lPointOnRaceCar - lCarTransform.wAxis;
                lvfZDist = rw::math::vpu::Dot(lWorldOffset, lCarTransform.zAxis);
                lvfXDist = rw::math::vpu::Dot(lWorldOffset, lCarTransform.xAxis);

                if (lvfZDist > lTrafficAABB.GetMax().Z() - KVF_CORNER_IMPACT_THRESHOLD                 // :7976
                    && (lvfXDist > lTrafficAABB.GetMax().X() - KVF_CORNER_IMPACT_THRESHOLD || lvfXDist < lTrafficAABB.GetMin().X() + KVF_CORNER_IMPACT_THRESHOLD))
                {
                    mbForceNoSlowMo = true;                                                        // :7980
                }
            }
        }
    }
}

// -------------------------------------------------------------------------------------------
// HandleCrashPredictionForRaceCarAndTrafficVehicle  @0x82640AB0 (93)  -- DWARF :1293
//
// Drain the averager: one HandleRaceCarTrafficCarPotentialContact per accumulated pair, then
// reset the pair count (`stw r24, 0x690(r30)` @0x82640C14).
// -------------------------------------------------------------------------------------------
void VehicleManager::HandleCrashPredictionForRaceCarAndTrafficVehicle(
    PotentialContactAverager* lpContactPairAverager,
    f32 lfTimestep,
    BrnPhysics::Vehicle::VehicleOutputInterface* lpVehicleOutputInterface,
    BrnPhysics::Vehicle::VehicleOutputRequestInterface* lpRequestOutputInterface,
    VehicleManagerOutputInterface* lpManagerOutputInterface,
    BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface)
{
    CGS_ASSERT_AT(lpContactPairAverager != 0,
        "lpContactPairAverager", CGS_ARTIST_BRNVEHICLEMANAGERRACECARTRAFFICCONTACT_FILE, 9523 /* ARTIST 0x82640AF4 */);
    CGS_ASSERT_AT(lpVehicleOutputInterface != 0,
        "lpVehicleOutputInterface", CGS_ARTIST_BRNVEHICLEMANAGERRACECARTRAFFICCONTACT_FILE, 9524 /* ARTIST 0x82640B18 */);
    CGS_ASSERT_AT(lpManagerOutputInterface != 0,
        "lpVehicleManagerOutputInterface", CGS_ARTIST_BRNVEHICLEMANAGERRACECARTRAFFICCONTACT_FILE, 9525 /* ARTIST 0x82640B3C */);

    CGS_ASSERT_AT(lpRequestOutputInterface != 0,
        "lpRequestOutputInterface", CGS_ARTIST_BRNVEHICLEMANAGERRACECARTRAFFICCONTACT_FILE, 9526 /* ARTIST 0x82640B60 */);
    CGS_ASSERT_AT(lpDeformationInterface != 0,
        "lpDeformationInterface", CGS_ARTIST_BRNVEHICLEMANAGERRACECARTRAFFICCONTACT_FILE, 9527 /* ARTIST 0x82640B84 */);

    for (u32 luPair = 0; luPair < lpContactPairAverager->muContactPairCount; ++luPair)
    {
        CgsSceneManager::SceneManagerIO::PotentialContact lAveraged;
        lpContactPairAverager->GetAveragedContactPoint(luPair, lAveraged);
        HandleRaceCarTrafficCarPotentialContact(lAveraged,
                                                lpRequestOutputInterface, lpVehicleOutputInterface,
                                                lpManagerOutputInterface, lpDeformationInterface,
                                                lfTimestep);
    }
    lpContactPairAverager->Construct();
}

// -------------------------------------------------------------------------------------------
// DoCrashPredictionForRaceCarAndTrafficVehicle  @0x82643D30 (159)  -- DWARF :1290
//
// One contact in: validate its normal, fold it into the averager, and -- only when the averager
// was already full -- flush and retry. The X360's finite check is three vcmpeqfp(n,n) lane tests
// with the offending vector streamed into the message (BrnVehicleManager.cpp:9486).
// -------------------------------------------------------------------------------------------
void VehicleManager::DoCrashPredictionForRaceCarAndTrafficVehicle(
    PotentialContactAverager* lpContactPairAverager,
    const CgsSceneManager::SceneManagerIO::PotentialContact* lpContact,
    f32 lfTimestep,
    BrnPhysics::Vehicle::VehicleOutputInterface* lpVehicleOutputInterface,
    BrnPhysics::Vehicle::VehicleOutputRequestInterface* lpRequestOutputInterface,
    VehicleManagerOutputInterface* lpManagerOutputInterface,
    BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface)
{
    CGS_ASSERT_AT(lpContactPairAverager != 0, "lpContactPairAverager", CGS_ARTIST_BRNVEHICLEMANAGER_RACECARTRAFFICCONTACT_FILE, 9479);
    CGS_ASSERT_AT(lpVehicleOutputInterface != 0, "lpVehicleOutputInterface", CGS_ARTIST_BRNVEHICLEMANAGER_RACECARTRAFFICCONTACT_FILE, 9480);
    CGS_ASSERT_AT(lpManagerOutputInterface != 0, "lpVehicleManagerOutputInterface", CGS_ARTIST_BRNVEHICLEMANAGER_RACECARTRAFFICCONTACT_FILE, 9481);
    CGS_ASSERT_AT(lpRequestOutputInterface != 0, "lpRequestOutputInterface", CGS_ARTIST_BRNVEHICLEMANAGER_RACECARTRAFFICCONTACT_FILE, 9482);
    CGS_ASSERT_AT(lpDeformationInterface != 0, "lpDeformationInterface", CGS_ARTIST_BRNVEHICLEMANAGER_RACECARTRAFFICCONTACT_FILE, 9483);

    CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lpContact->mNormal), "Invalid contact: " << lpContact->mNormal,
                         CGS_ARTIST_BRNVEHICLEMANAGER_RACECARTRAFFICCONTACT_FILE, 9486);

    if (!lpContactPairAverager->AddContactPair(*lpContact))
    {
        HandleCrashPredictionForRaceCarAndTrafficVehicle(
            lpContactPairAverager, lfTimestep, lpVehicleOutputInterface,
            lpRequestOutputInterface, lpManagerOutputInterface, lpDeformationInterface);
        lpContactPairAverager->AddContactPair(*lpContact);
    }
}

}   // namespace Vehicle
}   // namespace BrnPhysics
