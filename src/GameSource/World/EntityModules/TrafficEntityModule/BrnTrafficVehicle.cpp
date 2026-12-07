#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

#include "GameShared/GameClasses/Numeric/CgsRandom.h"
#include "GameSource/Math/BrnMathUtils.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficConstants.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficTweakConstants.h"   // the DWARF constant pool
#include "rw/math/fpu/scalar_operation.h"   // fpu::Lerp<float> (DWARF _compile/BrnTrafficUnity2.cpp:4453)
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficPatternGenerator.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficParam.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicleTypeRuntime.h"
#include "GameSource/World/Traffic/BrnVehicleSoaData.h"
#include "SharedClasses/Traffic/BrnTrafficHull.h"
#include "SharedClasses/Traffic/BrnTrafficSection.h"
#include "rw/math/vpu/matrix44affine_operation.h"
#include "rw/math/vpu/vector3_operation.h"
#include "rw/math/vpu/vector4_operation.h"

#include <cstdlib>   // getenv (BRN_SYMP_LATCH_CONTROL) -- DIAG, DELETE-WHEN-STABLE

#define CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE "..\\..\\..\\GameSource\\World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.cpp"
static const char KAC_ARTIST_ASSERT_SOURCE[] =
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
    "../World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.cpp";

namespace BrnTraffic
{
// X360 .data 0x8300D190. Zero in the image; an unnamed dynamic-initialiser thunk @0x82C67830
// seeds it: lfs f0, flt_820054CC (= 20.0f); vspltw v0,v0,0; stvx128 -> all four lanes 20.0f.
const VecFloat KF_VEHICLE_UPDATE_MATRIX_OLD_UP_FACTOR(20.0f);

namespace
{
const f32 KF_AXLE_LINE_TEST_HALF_HEIGHT = 10.0f;
const f32 KF_TRIANGLE_INTERSECT_EPSILON = 1.0e-8f;
const f32 KF_TRIANGLE_INTERSECT_EDGE_EPSILON = 1.0e-5f;
const f32 KF_MIN_CORRECTION_DIST_SQ = 2.5e-5f;
// Stand-in for the un-dumped flt_820C0BC0 (see ForceIntersectWithLane's FLAG); the value is
// the SDK's default IsZero tolerance.
const f32 KF_AXLE_LANE_NORMAL_EPSILON = 1.0e-6f;
// flt_82004270, splatted by InitialiseAsStandard @0x8275F828; LegacySrc spells it
// KF_VEHICLE_START_DISTANCE_FROM_TARGET.
// (now defined in its DWARF home, BrnTrafficTweakConstants.h:101.)
// The indicator period is fpu::Lerp(KF_VEHICLE_MIN/MAX_INDICATOR_FLASH_TIME, 0.5f) (folded to 0.3f; the
// reference still emits both header constants, ARTIST BrnTrafficUnity2 .rdata 0x820C0E0C / 0x820C0E10), and
// the alarm / give-up arms read KF_VEHICLE_MAX_INDICATOR_FLASH_TIME itself (0x82756E0C / 0x82756E68 load 0x820C0E10).
// The alarm arm toggles horn|left|right|headlights-flashed; the give-up arm toggles the two
// indicator bits (hazards). Masks read straight off 0x82756DEC / 0x82756E5C.
const u8  KX_EFFECT_ALARM_TOGGLE_MASK  = 0x0F;
const u8  KX_EFFECT_HAZARD_TOGGLE_MASK = 0x06;
const s32 KI_BULB_WARMTH_MAX = 255;

bool TriangleLineSegIntersect(
    Vector3 lV0,
    Vector3 lV1,
    Vector3 lV2,
    Vector3 lLineStart,
    Vector3 lLineDelta,
    Vector3& lPosition,
    Vector3& lTriNormal)
{
    const Vector3 lEdge1 = lV1 - lV0;
    const Vector3 lEdge2 = lV2 - lV0;
    const Vector3 lPVec = rw::math::vpu::Cross(lLineDelta, lEdge2);
    const f32 lfDeterminant = rw::math::vpu::Dot(lEdge1, lPVec);

    if (lfDeterminant <= KF_TRIANGLE_INTERSECT_EPSILON)
    {
        return false;
    }

    const f32 lfLow = -lfDeterminant * KF_TRIANGLE_INTERSECT_EDGE_EPSILON;
    const f32 lfHigh = lfDeterminant - lfLow;
    const Vector3 lTVec = lLineStart - lV0;
    const f32 lfU = rw::math::vpu::Dot(lTVec, lPVec);
    if (lfU < lfLow || lfU > lfHigh)
    {
        return false;
    }

    const Vector3 lQVec = rw::math::vpu::Cross(lTVec, lEdge1);
    const f32 lfV = rw::math::vpu::Dot(lLineDelta, lQVec);
    if (lfV < lfLow || lfU + lfV > lfHigh)
    {
        return false;
    }

    f32 lfLineParam = rw::math::vpu::Dot(lEdge2, lQVec);
    if (lfLineParam < lfLow || lfLineParam > lfHigh)
    {
        return false;
    }

    const f32 lfReciprocalDeterminant = 1.0f / lfDeterminant;
    lfLineParam *= lfReciprocalDeterminant;
    lPosition = lLineStart + lLineDelta * lfLineParam;
    lTriNormal = rw::math::vpu::Normalize(rw::math::vpu::Cross(lEdge1, lEdge2));
    return true;
}
}

bool Axle::TryIntersectWithLane(const LaneRung& lRung0, const LaneRung& lRung1)
{
    const Vector3 lOldPos = mPosAndWheelRadius.GetVector3();
    const Vector3 lUp = GetUp();
    const Vector3 lLineTop = lOldPos + lUp * KF_AXLE_LINE_TEST_HALF_HEIGHT;
    const Vector3 lLineBottom = lOldPos - lUp * KF_AXLE_LINE_TEST_HALF_HEIGHT;
    const Vector3 lLineDelta = lLineBottom - lLineTop;

    Vector3 lNewPos;
    Vector3 lNormal;
    if (!TriangleLineSegIntersect(
            lRung0.maPoints[0],
            lRung1.maPoints[1],
            lRung0.maPoints[1],
            lLineTop,
            lLineDelta,
            lNewPos,
            lNormal)
        && !TriangleLineSegIntersect(
            lRung0.maPoints[0],
            lRung1.maPoints[0],
            lRung1.maPoints[1],
            lLineTop,
            lLineDelta,
            lNewPos,
            lNormal))
    {
        return false;
    }

    if (rw::math::vpu::MagnitudeSquared(lNewPos - lOldPos) > KF_MIN_CORRECTION_DIST_SQ)
    {
        mPosAndWheelRadius.SetVector3(lNewPos);
    }

    CGS_ASSERT_AT(BrnMath::IsNormal(lNormal),
               "Non unit-length normal returned from line-tri intersection", KAC_ARTIST_ASSERT_SOURCE, 200);
    CGS_ASSERT_AT(lNormal.mV.y > 0.0f,
               "Upside-down normal being returned from axle-lane intersection", KAC_ARTIST_ASSERT_SOURCE, 201);
    SetUp(lNormal);
    return true;
}

// Axle::ForceIntersectWithLane @0x8275ED98. Drop the axle onto the plane of the lane
// quad, along the axle's own up vector, and adopt the lane normal as the new up.
// Reached by Vehicle::InitialiseAsStandard @0x8275F3A0 AND ::InitialiseAsTrailer, so it is
// NOT trailer-only; the ship form takes two rungs, not (hull, segment) as LegacySrc did.
// The ship dropped LegacySrc's Abs(normal.y) and the +/-KF_AXLE_MAX_ADJUST_DISTANCE clamp:
// neither appears anywhere between the normal assert and the store.
void Axle::ForceIntersectWithLane(const LaneRung& lRung0, const LaneRung& lRung1)
{
    const Vector3 lCorner0 = lRung0.maPoints[0];
    const Vector3 lEdge0   = lRung0.maPoints[1] - lCorner0;
    const Vector3 lEdge1   = lRung1.maPoints[1] - lCorner0;

    const Vector3 lNormal = rw::math::vpu::Normalize(rw::math::vpu::Cross(lEdge1, lEdge0));
    CGS_ASSERT(rw::math::vpu::IsValid(lNormal), "Invalid normal on lane");

    const f32 lfPlaneDist   = rw::math::vpu::Dot(lNormal, lCorner0);
    const Vector3 lUp       = GetUp();
    const f32 lfUpDotNormal = rw::math::vpu::Dot(lNormal, lUp);

    // FLAG (assert-only): the console compares |lfUpDotNormal| against rodata flt_820C0BC0,
    // which is un-dumped; the SDK default tolerance stands in, as it already does for
    // UpdateMatrix's "Bad AT vector" guard. DELETE-WHEN that literal is dumped.
    CGS_ASSERT(lfUpDotNormal > KF_AXLE_LANE_NORMAL_EPSILON
                   || lfUpDotNormal < -KF_AXLE_LANE_NORMAL_EPSILON,
               "Traffic vehicle has axle at right angles to the lane");

    const Vector3 lOldPos = mPosAndWheelRadius.GetVector3();
    const f32 lfIsectParam =
        (lfPlaneDist - rw::math::vpu::Dot(lNormal, lOldPos)) / lfUpDotNormal;

    mPosAndWheelRadius.SetVector3(lOldPos + lUp * lfIsectParam);
    SetUp(lNormal);
}

// Vehicle::SetSpeed. DWARF BrnTrafficVehicle.h:321; EXPORT HOLE (no per-function JSON), so
// the lane comes from the committed GetSpeed pair: mSpeed_DistAcrossLane_SwerveAmount_W lane
// 0. Its hot caller is the per-vehicle driving update, not the trailer path.
void Vehicle::SetSpeed(VecFloat lfSpeed)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 668);
    CGS_ASSERT_AT(lfSpeed.mV.x == lfSpeed.mV.x, "RwMath::IsValid( lfValue )", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 669);
    mSpeed_DistAcrossLane_SwerveAmount_W.mV.x = lfSpeed.mV.x;
}

Vector3 Vehicle::CalcTowBarPos(Matrix44Affine lTransform, const VehicleTypeRuntime* lpTypeRuntime) const
{
    // Header-inline in the original (DWARF BrnTrafficVehicle.h:1373..:1378; ARTIST keeps this one copy):
    // asserts li r5,0x55d/0x55e/0x55f at 0x8270F9F0/0x8270FA14/0x8270FBD4 name the header.
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1373);
    CGS_ASSERT_AT(lpTypeRuntime != 0, "lpVehicleTypeRuntime", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1374);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lTransform), "RwMath::IsValid( lTransform )", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1375);

    // DWARF h:1377 lLocalPos / h:1378 lWorldPos; ARTIST 0x8270FBE8..0x8270FC04: At * splat(pivot) + Pos.
    const Vector3 lLocalPos = lTransform.At() * lpTypeRuntime->GetCabPivotDistance();
    const Vector3 lWorldPos = lTransform.Pos() + lLocalPos;
    return lWorldPos;
}

void VehicleAxles::UpdateRearAxleForRoadCollision(const Param* lpParam, Hull** lpapHulls)
{
    CGS_ASSERT_AT(lpParam != 0,
        "lpParam", KAC_ARTIST_ASSERT_SOURCE, 284 /* ARTIST 0x8275F300 */);
    CGS_ASSERT_AT(lpapHulls != 0,
        "lpapHulls", KAC_ARTIST_ASSERT_SOURCE, 285 /* ARTIST 0x8275F324 */);

    for (u32 luHistoryIndex = 0;
         luHistoryIndex < KU_PARAM_NUM_SEGMENTS_TO_REMEMBER - 1;
         ++luHistoryIndex)
    {
        u32 luSegmentIndex;
        u32 luHullIndex;
        lpParam->GetHistoryEntry(luHistoryIndex, &luSegmentIndex, &luHullIndex);

        const LaneRung& lRung0 = lpapHulls[luHullIndex]->mpaRungs[luSegmentIndex];
        const LaneRung& lRung1 = lpapHulls[luHullIndex]->mpaRungs[luSegmentIndex + 1];
        if (mBackAxle.TryIntersectWithLane(lRung0, lRung1))
        {
            return;
        }
    }
}

// VehicleAxles::SetFromVehicleTransform (X360 @0x82756738), tail-called only by
// Vehicle::InitialiseAsStatic @0x827567F0. No lane intersection and no physics.
// Lane facts: front/back = At*axleOffset + Pos, stored xyz-only (vrlimi keeps the old lane 3);
// both plus lanes then take VehicleTypeUpdateData::mfWheelRadius; both ups take Up() the same
// xyz-only way. The offsets are splats of lanes 3 and 2 of the type runtime's pivot vector.
void VehicleAxles::SetFromVehicleTransform(Matrix44Affine lTransform,
                                           const VehicleTypeRuntime* lpVehicleTypeRuntime,
                                           const VehicleTypeUpdateData* lpVehicleTypeUpdate)
{
    const Vector3 lAt = lTransform.At();
    const Vector3 lPos = lTransform.Pos();

    mFrontAxle.mPosAndWheelRadius.SetVector3(
        lPos + lAt * lpVehicleTypeRuntime->GetForwardAxleOffset());
    mBackAxle.mPosAndWheelRadius.SetVector3(
        lPos + lAt * lpVehicleTypeRuntime->GetBackAxleOffset());

    mFrontAxle.mPosAndWheelRadius.SetPlus(lpVehicleTypeUpdate->mfWheelRadius);
    mBackAxle.mPosAndWheelRadius.SetPlus(lpVehicleTypeUpdate->mfWheelRadius);

    mFrontAxle.SetUp(lTransform.Up());
    mBackAxle.SetUp(lTransform.Up());
}

void Vehicle::Construct(VehicleAxles* lpAxles, Matrix44Affine& lOutMatrix)
{
    CGS_ASSERT_AT(lpAxles != 0, "lpAxles", CGS_ARTIST_FILE, 344);

    lpAxles->mFrontAxle.Initialise();
    lpAxles->mBackAxle.Initialise();
    lOutMatrix.SetIdentity();

    mxFlags = 0;
    mfPhysicalTime = 0.0f;
    mxEffectState = 0;
    mfSympCrashTime = 0.0f;
    muOtherHalfIndex = static_cast<u16>(KU_INVALID_VEHICLE);
    muCrashTrafficType = static_cast<u8>(BrnPhysics::Vehicle::eCrashTrafficType_Invalid);
    mSympCrashTarget = 0xFFFFFFFF;
    meSympCrashState = E_SYMPATHETIC_NONE;
}

// Vehicle::InitialiseAsStandard (X360 @0x8275F3A0) -- makes a DRIVING traffic car exist on a
// lane param. Assert order is the asm's, baked at BrnTrafficVehicle.cpp:390-399.
//
// TWO ASM-FORCED DIVERGENCES FROM LegacySrc: the ship writes 0.0f into the W lane of
// mSpeed_DistAcrossLane_SwerveAmount_W where the reference wrote lpVehicleTraits->GetSwervingModifier()
// (arg_5C is read nowhere but the null assert), and it seats the axles with
// ForceIntersectWithLane against the param's history rung pair instead of a plain Y-axis up.
void Vehicle::InitialiseAsStandard(
    VehicleAxles* lpAxles,
    Matrix44Affine& lOutMatrix,
    const Param* lpParam,
    f32 lfRandomVal,
    Hull** lpapHulls,
    u32 luVehicleType,
    const VehicleTypeRuntime* lpVehicleTypeRuntime,
    const VehicleTypeUpdateData* lpVehicleTypeUpdate,
    const VehicleTraits* lpVehicleTraits,
    f32 lfDistAcrossLane,
    f32 lfSpeed,
    Vector3 lParamPos,
    Vector3 lParamDirection,
    u32 luVehicle,
    VehicleSoaData& lVehicleSoaData,
    u16 luTrailerIndex)
{
    CGS_ASSERT_AT(lpAxles != 0, "lpAxles", CGS_ARTIST_FILE, 390);
    CGS_ASSERT_AT(lpParam != 0, "lpParam", CGS_ARTIST_FILE, 391);
    CGS_ASSERT_AT(lpapHulls != 0, "lpapHulls", CGS_ARTIST_FILE, 392);
    CGS_ASSERT_AT(lpVehicleTypeRuntime != 0, "lpVehicleTypeRuntime", CGS_ARTIST_FILE, 393);
    CGS_ASSERT_AT(lpVehicleTypeUpdate != 0, "lpVehicleTypeUpdate", CGS_ARTIST_FILE, 394);
    CGS_ASSERT_AT(lpVehicleTraits != 0, "lpVehicleTraits", CGS_ARTIST_FILE, 395);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lParamPos), "RwMath::IsValid( lParamPos )", CGS_ARTIST_FILE, 396);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lParamDirection), "RwMath::IsValid( lParamDirection )", CGS_ARTIST_FILE, 397);
    CGS_ASSERT_AT(!lVehicleSoaData.mAliveVehicles.IsBitSet(luVehicle),
               "!lVehicleSoaData.mAliveVehicles.IsBitSet( luVehicle )", CGS_ARTIST_FILE, 398);
    CGS_ASSERT_AT((luTrailerIndex >= KU_TRAILER_TRAFFIC_OFFSET
                && luTrailerIndex < KU_MAX_TOTAL_TRAFFIC)
                   || luTrailerIndex == KU_INVALID_VEHICLE,
               "( luTrailerIndex >= KU_TRAILER_TRAFFIC_OFFSET && luTrailerIndex < "
               "KU_MAX_TOTAL_TRAFFIC ) || luTrailerIndex == KU_INVALID_VEHICLE", CGS_ARTIST_FILE, 399);
    (void)lpVehicleTraits;   // assert-only in the ship body

    mxFlags = E_FLAG_ALIVE;
    lVehicleSoaData.mAliveVehicles.SetBit(luVehicle);

    const Vector3 lFrontAxlePos =
        lParamPos - lParamDirection * KF_VEHICLE_START_DISTANCE_FROM_TARGET;
    const Vector3 lBackAxlePos =
        lFrontAxlePos
        - lParamDirection * (lpVehicleTypeRuntime->GetForwardAxleOffset()
                             - lpVehicleTypeRuntime->GetBackAxleOffset());

    mfRandomVal   = lfRandomVal;
    muSpecies     = E_SPECIES_STANDARD;
    muVehicleType = static_cast<u8>(luVehicleType);

    lpAxles->mFrontAxle.mPosAndWheelRadius.SetVector3(lFrontAxlePos);
    lpAxles->mBackAxle.mPosAndWheelRadius.SetVector3(lBackAxlePos);
    lpAxles->mFrontAxle.mPosAndWheelRadius.SetPlus(lpVehicleTypeUpdate->mfWheelRadius);
    lpAxles->mBackAxle.mPosAndWheelRadius.SetPlus(lpVehicleTypeUpdate->mfWheelRadius);

    u32 luSegmentIndex;
    u32 luHullIndex;
    lpParam->GetHistoryEntry(0, &luSegmentIndex, &luHullIndex);
    const LaneRung& lRung0 = lpapHulls[luHullIndex]->mpaRungs[luSegmentIndex];
    const LaneRung& lRung1 = lpapHulls[luHullIndex]->mpaRungs[luSegmentIndex + 1];
    lpAxles->mFrontAxle.ForceIntersectWithLane(lRung0, lRung1);
    lpAxles->mBackAxle.ForceIntersectWithLane(lRung0, lRung1);

    UpdateMatrix(lpAxles, lOutMatrix, lpVehicleTypeRuntime,
                 rw::math::vpu::GetVector3_YAxis());

    mxEffectState           = 0;
    miBrakelightState       = 0;
    miPhysicalReason        = -1;
    muHeadlightWarmth       = 0xFF;
    muHeadlightFlashPattern = PatternGenerator::E_HEADLIGHTFLASH_COUNT;
    muHeadlightFlashState   = 0xFF;

    mPitch_Roll_Steering_WheelRot.SetZero();
    {
        const Vector4 lAggregateValue(lfSpeed, lfDistAcrossLane, 0.0f, 0.0f);
        mSpeed_DistAcrossLane_SwerveAmount_W = lAggregateValue;
    }

    miManoeuvre      = E_MANOEUVRE_NONE;
    mfSwerveTime     = 0.0f;
    muOtherHalfIndex = luTrailerIndex;
    mLinearVelocity  = lOutMatrix.At() * mSpeed_DistAcrossLane_SwerveAmount_W.mV.x;

    if (luTrailerIndex != KU_INVALID_VEHICLE)
    {
        lVehicleSoaData.mArticulatedVehicles.SetBit(luVehicle);
    }

    muCrashTrafficType = static_cast<u8>(BrnPhysics::Vehicle::eCrashTrafficType_Invalid);
    mSympCrashTarget = 0xFFFFFFFF;
}

// Vehicle::InitialiseAsStatic (X360 @0x827567F0) -- makes a parked traffic car exist. No
// physics body, no lane Param, no plan: stamp the record alive, copy the authored
// StaticTrafficVehicle transform to the module's transform slot, seat both axles off it.
//
// Assert order is the asm's, baked at BrnTrafficVehicle.cpp:475-479. The two
// CgsFastBitArray.h:396/:431 range asserts the asm also inlines belong to FastBitArray's own
// checked accessors, not to this body.
//
// mLinearVelocity: the asm multiplies the At axis by the just-zeroed speed lane rather than
// storing a literal zero vector. Kept in that form so the intent survives.
void Vehicle::InitialiseAsStatic(
    VehicleAxles* lpAxles,
    Matrix44Affine& lOutMatrix,
    f32 lfRandomVal,
    u32 luVehicleType,
    const VehicleTypeRuntime* lpVehicleTypeRuntime,
    const VehicleTypeUpdateData* lpVehicleTypeUpdate,
    Matrix44Affine::InParam lTransform,
    u32 luVehicle,
    VehicleSoaData& lVehicleSoaData)
{
    CGS_ASSERT_AT(lpAxles != 0, "lpAxles", CGS_ARTIST_FILE, 475);
    CGS_ASSERT_AT(lpVehicleTypeRuntime != 0, "lpVehicleTypeRuntime", CGS_ARTIST_FILE, 476);
    CGS_ASSERT_AT(lpVehicleTypeUpdate != 0, "lpVehicleTypeUpdate", CGS_ARTIST_FILE, 477);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lTransform), "RwMath::IsValid( lTransform )", CGS_ARTIST_FILE, 478);
    CGS_ASSERT_AT(!lVehicleSoaData.mAliveVehicles.IsBitSet(luVehicle),
               "!lVehicleSoaData.mAliveVehicles.IsBitSet( luVehicle )", CGS_ARTIST_FILE, 479);

    mxFlags = E_FLAG_ALIVE;
    lVehicleSoaData.mAliveVehicles.SetBit(luVehicle);

    mfRandomVal = lfRandomVal;
    muSpecies = E_SPECIES_STATIC;
    muVehicleType = static_cast<u8>(luVehicleType);

    lOutMatrix = lTransform;

    mxEffectState = 0;
    muHeadlightWarmth = 0;
    muHeadlightFlashPattern = PatternGenerator::E_HEADLIGHTFLASH_COUNT;
    muHeadlightFlashState = 0xFF;
    miBrakelightState = 0;
    miPhysicalReason = -1;

    lpAxles->SetFromVehicleTransform(lTransform, lpVehicleTypeRuntime, lpVehicleTypeUpdate);

    mPitch_Roll_Steering_WheelRot.SetZero();
    mSpeed_DistAcrossLane_SwerveAmount_W.SetZero();

    miManoeuvre = E_MANOEUVRE_NONE;
    mfSwerveTime = 0.0f;
    muOtherHalfIndex = static_cast<u16>(KU_INVALID_VEHICLE);
    muCrashTrafficType = static_cast<u8>(BrnPhysics::Vehicle::eCrashTrafficType_Invalid);

    mLinearVelocity = lTransform.At() * mSpeed_DistAcrossLane_SwerveAmount_W.mV.x;
    mSympCrashTarget = 0xFFFFFFFF;
}

void Vehicle::InitialiseAsTrailer(
    VehicleAxles* lpAxles,
    Matrix44Affine& lOutMatrix,
    const Param* lpParam,
    f32 lfRandomVal,
    Hull** lpapHulls,
    u32 luVehicleType,
    const VehicleTypeRuntime* lpVehicleTypeRuntime,
    const VehicleTypeUpdateData* lpVehicleTypeUpdate,
    const Vehicle* lpCabVehicle,
    Matrix44Affine::InParam lCabTransform,
    const VehicleTypeUpdateData* lpCabVehicleTypeUpdate,
    const VehicleTypeRuntime* lpCabVehicleTypeRuntime,
    u32 luVehicle,
    VehicleSoaData& lVehicleSoaData,
    u16 luCabIndex)
{
    CGS_ASSERT_AT(lpAxles != 0, "lpAxles", CGS_ARTIST_FILE, 539);
    CGS_ASSERT_AT(lpParam != 0, "lpParam", CGS_ARTIST_FILE, 540);
    CGS_ASSERT_AT(lpapHulls != 0, "lpapHulls", CGS_ARTIST_FILE, 541);
    CGS_ASSERT_AT(lpVehicleTypeRuntime != 0, "lpVehicleTypeRuntime", CGS_ARTIST_FILE, 542);
    CGS_ASSERT_AT(lpVehicleTypeUpdate != 0, "lpVehicleTypeUpdate", CGS_ARTIST_FILE, 543);
    CGS_ASSERT_AT(lpCabVehicle != 0, "lpCabVehicle", CGS_ARTIST_FILE, 544);
    CGS_ASSERT_AT(lpCabVehicleTypeUpdate != 0, "lpCabVehicleTypeUpdate", CGS_ARTIST_FILE, 545);
    CGS_ASSERT_AT(lpCabVehicleTypeRuntime != 0, "lpCabVehicleTypeRuntime", CGS_ARTIST_FILE, 546);
    // The baked string spells the bound KU_MAX_TRAFFIC; KU_MAX_TOTAL_TRAFFIC is its home name.
    CGS_ASSERT(luVehicle < KU_MAX_TOTAL_TRAFFIC, "luVehicle < KU_MAX_TRAFFIC");
    CGS_ASSERT_AT(!lVehicleSoaData.mAliveVehicles.IsBitSet(luVehicle),
               "!lVehicleSoaData.mAliveVehicles.IsBitSet( luVehicle )", CGS_ARTIST_FILE, 547);
    CGS_ASSERT_AT(luCabIndex < KU_MAX_STANDARD_TRAFFIC,
               "luCabIndex < KU_MAX_STANDARD_TRAFFIC", CGS_ARTIST_FILE, 548);

    mxFlags = E_FLAG_ALIVE;
    lVehicleSoaData.mAliveVehicles.SetBit(luVehicle);
    mfRandomVal = lfRandomVal;
    muSpecies = E_SPECIES_TRAILER;
    muVehicleType = static_cast<u8>(luVehicleType);

    Matrix44Affine lTransform = lCabTransform;
    const Vector3 lArticulationPoint =
        lpCabVehicle->CalcTowBarPos(lCabTransform, lpCabVehicleTypeRuntime);
    const Vector3 lFrontAxlePos =
        CalcFrontAxlePos(lTransform, lArticulationPoint, lpVehicleTypeRuntime);
    const Vector3 lBackAxlePos =
        lFrontAxlePos
        - lTransform.At()
            * (lpVehicleTypeRuntime->GetForwardAxleOffset()
               - lpVehicleTypeRuntime->GetBackAxleOffset());

    lpAxles->mFrontAxle.mPosAndWheelRadius.SetVector3(lFrontAxlePos);
    lpAxles->mBackAxle.mPosAndWheelRadius.SetVector3(lBackAxlePos);
    lpAxles->mFrontAxle.mPosAndWheelRadius.SetPlus(lpVehicleTypeUpdate->mfWheelRadius);
    lpAxles->mBackAxle.mPosAndWheelRadius.SetPlus(lpVehicleTypeUpdate->mfWheelRadius);

    u32 luSegmentIndex;
    u32 luHullIndex;
    lpParam->GetHistoryEntry(0, &luSegmentIndex, &luHullIndex);
    const LaneRung& lRung0 = lpapHulls[luHullIndex]->mpaRungs[luSegmentIndex];
    const LaneRung& lRung1 = lpapHulls[luHullIndex]->mpaRungs[luSegmentIndex + 1];
    lpAxles->mFrontAxle.ForceIntersectWithLane(lRung0, lRung1);
    lpAxles->mBackAxle.ForceIntersectWithLane(lRung0, lRung1);

    UpdateMatrix(
        lpAxles,
        lTransform,
        lpVehicleTypeRuntime,
        rw::math::vpu::GetVector3_YAxis());
    lOutMatrix = lTransform;

    mxEffectState = 0;
    muHeadlightWarmth = 0xFF;
    mPitch_Roll_Steering_WheelRot.SetZero();
    muHeadlightFlashState = 0xFF;
    mSpeed_DistAcrossLane_SwerveAmount_W.SetZero();
    miBrakelightState = 0;
    muHeadlightFlashPattern = 3;
    miPhysicalReason = -1;
    SetSpeed(lpCabVehicle->GetSpeed());
    miManoeuvre = E_MANOEUVRE_NONE;
    muOtherHalfIndex = luCabIndex;
    mfSwerveTime = 0.0f;
    mLinearVelocity = lOutMatrix.At() * mSpeed_DistAcrossLane_SwerveAmount_W.mV.x;

    lVehicleSoaData.mArticulatedVehicles.SetBit(luVehicle);
    muCrashTrafficType = static_cast<u8>(BrnPhysics::Vehicle::eCrashTrafficType_Invalid);
    mSympCrashTarget = 0xFFFFFFFF;
}

void Vehicle::OnPhysical(BrnPhysics::Vehicle::eCrashTrafficType leCrashTrafficType)
{
    muCrashTrafficType = static_cast<u8>(leCrashTrafficType);
    mfPhysicalTime = 0.0f;

    if (leCrashTrafficType == BrnPhysics::Vehicle::eCrashTrafficType_Slammed)
    {
        mxFlags |= E_FLAG_LEFT_SLAMMED;
    }
}

// Vehicle::UpdateMatrix (X360 @0x82757768) -- rebuild a traffic car's world transform from
// its two axle positions and axle up-vectors. DWARF BrnTrafficVehicle.h:310; the ship grew
// the `Vector3 lOldUp` fourth parameter the LegacySrc three-parameter form lacked.
//
// Lane facts, in asm order: At = Normalize(frontPos - backPos); Up = Normalize(lOldUp*K +
// frontUp + backUp); Pos = frontPos - At*GetForwardAxleOffset(); Right = Normalize(Cross(Up,
// At)); matrix Up = Normalize(Cross(At, Right)); mLinearVelocity = At * GetSpeed(). Both
// crosses use the vpermwi 0x63 (yzx) form, i.e. right-handed Gram-Schmidt for Right/Up/At
// row order.
//
// FLAG (assert-only, behaviour-neutral): the "Bad AT vector" guard compares each |lAxleDelta|
// lane against an explicit epsilon at rodata flt_820C0BC0, which is unread. Reproduced with
// the SDK's default-tolerance IsZero() rather than a made-up constant. DELETE-WHEN that
// literal is dumped out of the .i64.
void Vehicle::UpdateMatrix(const VehicleAxles* lpAxles,
                           Matrix44Affine& lOutMatrix,
                           const VehicleTypeRuntime* lpVehicleTypeRuntime,
                           Vector3 lOldUp)
{
    CGS_ASSERT_AT(lpAxles != 0, "lpAxles", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1447);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lOldUp), "IsValid(lOldUp)", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1448);

    const Vector3 lFrontAxlePos = lpAxles->mFrontAxle.mPosAndWheelRadius.GetVector3();
    const Vector3 lBackAxlePos  = lpAxles->mBackAxle.mPosAndWheelRadius.GetVector3();
    const Vector3 lAxleDelta    = lFrontAxlePos - lBackAxlePos;

    // X360 streams "Bad AT vector in traffic. Vehicle type <t>, front axle = <v>, back axle
    // = <v>"; the stringized condition carries the same guard.
    CGS_ASSERT_AT(!rw::math::vpu::IsZero(lAxleDelta), "Bad AT vector in traffic", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1454);

    const Vector3 lAt = rw::math::vpu::Normalize(lAxleDelta);

    const Vector3 lAxleUpSum = lpAxles->mFrontAxle.GetUp() + lpAxles->mBackAxle.GetUp();
    const Vector3 lUp = rw::math::vpu::Normalize(
        lOldUp * KF_VEHICLE_UPDATE_MATRIX_OLD_UP_FACTOR.mV.x + lAxleUpSum);

    // X360 streams "Invalid UP calculating traffic matrix: <up> (front axle UP = <v>,
    // rear axle UP = <v> )".
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lUp), "Invalid UP calculating traffic matrix", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1461);

    lOutMatrix.At() = lAt;
    lOutMatrix.Pos() = lFrontAxlePos - lAt * lpVehicleTypeRuntime->GetForwardAxleOffset();
    lOutMatrix.Right() = rw::math::vpu::Normalize(rw::math::vpu::Cross(lUp, lAt));
    lOutMatrix.Up() =
        rw::math::vpu::Normalize(rw::math::vpu::Cross(lAt, lOutMatrix.Right()));

    // X360 streams "Invalid traffic vehicle transform: <matrix>".
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lOutMatrix), "Invalid traffic vehicle transform", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1470);

    // The asm calls the checked GetSpeed() accessor here (bl @0x82757E1C).
    mLinearVelocity = lAt * GetSpeed().mV.x;
}

// Front-axle position bridge (X360 @0x82753428): one vmaddfp pushing the articulation point
// forward along At() by (forward axle offset - trailer pivot), after a per-row NaN check.
Vector3 Vehicle::CalcFrontAxlePos(Matrix44Affine lTransform,
                                  Vector3 lArticulationPoint,
                                  const VehicleTypeRuntime* lpVehicleTypeRuntime) const
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1398);
    CGS_ASSERT_AT(lpVehicleTypeRuntime != 0, "lpVehicleTypeRuntime", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1399);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lTransform), "RwMath::IsValid( lTransform )", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1400);

    const f32 lfReach = lpVehicleTypeRuntime->GetForwardAxleOffset()
                        - lpVehicleTypeRuntime->GetTrailerPivotDistance();
    return lArticulationPoint + lTransform.At() * lfReach;
}

// Vehicle::UpdateEffects (X360 @0x82756D48, DWARF BrnTrafficVehicle.h:302) -- one blink step
// for the headlight-flash pattern, the indicators and the two bulb-warmth ramps.
//
// The ship grew three things over LegacySrc: the crash prologue, an ALARM arm and a GIVE_UP
// arm. Both new arms run the indicator timer on the 0.4f period, toggle a fixed effect-state
// mask, then SKIP the flash/indicator work and carry IsLeftIndicatorOn() forward as the
// indicator-bulb condition.
void Vehicle::UpdateEffects(f32 lfTimeDelta, s32 liBulbWarmthDelta, CgsNumeric::Random* lpRand)
{
    bool lbIndicatorLit = false;

    if (IsCrashing() || IsSympatheticallyCrashing())
    {
        SetFlashingHeadlights(false, lpRand);
    }

    if (IsAlarmOn())
    {
        mfIndicatorTimeToFlash -= lfTimeDelta;
        if (mfIndicatorTimeToFlash < 0.0f)
        {
            mfIndicatorTimeToFlash += KF_VEHICLE_MAX_INDICATOR_FLASH_TIME;
            mxEffectState ^= KX_EFFECT_ALARM_TOGGLE_MASK;
        }
        lbIndicatorLit = IsLeftIndicatorOn();
    }
    else if (GetCurrentManoeuvre() == E_MANOEUVRE_GIVE_UP)
    {
        mfIndicatorTimeToFlash -= lfTimeDelta;
        if (mfIndicatorTimeToFlash < 0.0f)
        {
            mfIndicatorTimeToFlash += KF_VEHICLE_MAX_INDICATOR_FLASH_TIME;
            mxEffectState ^= KX_EFFECT_HAZARD_TOGGLE_MASK;
        }
        lbIndicatorLit = IsLeftIndicatorOn();
    }
    else
    {
        if (IsFlashingHeadlights())
        {
            bool lbHeadlightsFlashed = AreHeadlightsFlashed();

            const bool lbPatternPlaying = PatternGenerator::UpdateHeadlightFlash(
                muHeadlightFlashPattern, lfTimeDelta, &mfHeadlightTimeToFlash,
                &muHeadlightFlashState, &lbHeadlightsFlashed);

            SetHeadlightsFlashed(lbHeadlightsFlashed);

            if (!lbPatternPlaying)
            {
                SetFlashingHeadlights(false, lpRand);
            }
        }

        if (IsIndicatingLeft() || IsIndicatingRight())
        {
            mfIndicatorTimeToFlash -= lfTimeDelta;
            if (mfIndicatorTimeToFlash < 0.0f)
            {
                if (IsIndicatingLeft())
                {
                    ToggleLeftIndicatorOn();
                }
                if (IsIndicatingRight())
                {
                    ToggleRightIndicatorOn();
                }
                mfIndicatorTimeToFlash += rw::math::fpu::Lerp(KF_VEHICLE_MIN_INDICATOR_FLASH_TIME,
                                                              KF_VEHICLE_MAX_INDICATOR_FLASH_TIME, 0.5f);
            }
        }
    }

    CGS_ASSERT(IsAlive(), "IsAlive()");   // baked BrnTrafficVehicle.h:1743

    s32 liHeadlightWarmth = muHeadlightWarmth;
    if (AreHeadlightsFlashed())
    {
        liHeadlightWarmth -= liBulbWarmthDelta;
        if (liHeadlightWarmth < 0) { liHeadlightWarmth = 0; }
    }
    else
    {
        liHeadlightWarmth += liBulbWarmthDelta;
        if (liHeadlightWarmth > KI_BULB_WARMTH_MAX) { liHeadlightWarmth = KI_BULB_WARMTH_MAX; }
    }
    muHeadlightWarmth = static_cast<u8>(liHeadlightWarmth);

    s32 liIndicatorWarmth = muIndicatorBulbWarmth;
    if (lbIndicatorLit
        || (IsIndicatingLeft() && IsLeftIndicatorOn())
        || (IsIndicatingRight() && IsRightIndicatorOn()))
    {
        liIndicatorWarmth += liBulbWarmthDelta;
        if (liIndicatorWarmth > KI_BULB_WARMTH_MAX) { liIndicatorWarmth = KI_BULB_WARMTH_MAX; }
    }
    else
    {
        liIndicatorWarmth -= liBulbWarmthDelta;
        if (liIndicatorWarmth < 0) { liIndicatorWarmth = 0; }
    }
    muIndicatorBulbWarmth = static_cast<u8>(liIndicatorWarmth);
}

// Packed lanes:
//   mSpeed_DistAcrossLane_SwerveAmount_W = { Speed, DistAcrossLane, SwerveAmount, - }
//   mPitch_Roll_Steering_WheelRot        = { Pitch, Roll, Steering, WheelRot }
// Getters broadcast one lane (vspltw); setters insert one lane (vrlimi), others intact.
// The four lane getters read through the SDK's VecFloatRef (ARTIST GetSpeed 0x8270DCC4:
// addi rX,this,0x10; lvx128; vspltw), with the header's assert lines baked in.
VecFloat Vehicle::GetSpeed() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 619 /* ARTIST 0x8270DCAC */);
    return mSpeed_DistAcrossLane_SwerveAmount_W.GetX();
}

VecFloat Vehicle::GetDistAcrossLane() const
{
    CGS_ASSERT(IsAlive(), "IsAlive()");
    return VecFloat(__vspltw(mSpeed_DistAcrossLane_SwerveAmount_W.mV, 1));
}

VecFloat Vehicle::GetSwerveAmount() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 633 /* ARTIST 0x827533E4 */);
    return mSpeed_DistAcrossLane_SwerveAmount_W.GetZ();
}

VecFloat Vehicle::GetSteering() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 654 /* ARTIST 0x8270DD24 */);
    return mPitch_Roll_Steering_WheelRot.GetZ();
}

VecFloat Vehicle::GetWheelRot() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 661 /* ARTIST 0x8270DD9C */);
    return mPitch_Roll_Steering_WheelRot.GetW();
}

Vector4 Vehicle::GetPitch_Roll_Steering_WheelRot() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 717 /* ARTIST 0x8270E054 */);
    return mPitch_Roll_Steering_WheelRot;
}

Vector3 Vehicle::GetTargetPos() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 743 /* ARTIST 0x8270E234 */);
    return mTargetPos;
}

Vector3 Vehicle::GetLinearVelocity() const
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 761);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(mLinearVelocity), "IsValid( mLinearVelocity )", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 762);
    return mLinearVelocity;
}

f32 Vehicle::GetSwerveTime() const
{
    CGS_ASSERT(IsAlive(), "IsAlive()");
    return mfSwerveTime;
}

f32 Vehicle::GetRandomVal() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 725 /* ARTIST 0x8270E0C4 */);
    return mfRandomVal;
}

// Vehicle+0x44 / +0x60 accessors. The console reads/accumulates both fields inline
// (DriveTowardsTarget @0x8273E27C / @0x8273E664, GenerateDriverInputs @0x827492A8 /
// @0x827492D4); the fields are private, so these are the by-name spellings.
f32 Vehicle::GetPhysicalTime() const
{
    return mfPhysicalTime;
}

f32 Vehicle::GetManoeuvreTime() const
{
    return mfManoeuvreTime;
}

void Vehicle::AddPhysicalTime(f32 lfDelta)
{
    mfPhysicalTime += lfDelta;
}

void Vehicle::AddManoeuvreTime(f32 lfDelta)
{
    mfManoeuvreTime += lfDelta;
}

// DWARF BrnTrafficVehicle.h:484 -- no out-of-line symbol; UpdateStuckReverseManoeuvre @0x82719430
// folds it to one store (0x8271984C `stfs f0(0.0), 0x60(r29)`).
void Vehicle::ResetManoeuvreTime(f32 lfTime)
{
    mfManoeuvreTime = lfTime;
}

s32 Vehicle::GetPhysicalReason() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1806 /* ARTIST 0x8270556C */);
    return miPhysicalReason;
}

CgsSceneManager::EntityId Vehicle::GetSympatheticCrashTarget() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1788 /* ARTIST 0x82705484 */);
    CGS_ASSERT_AT(static_cast<u32>(mSympCrashTarget) != 0xFFFFFFFF,
        "mSympCrashTarget.IsValid()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1789 /* ARTIST 0x827054AC */);

    return mSympCrashTarget;
}

// Warmth is a u8 [0,255]; the asm returns the byte times 1/255 (0.0039215689f).
f32 Vehicle::GetHeadlightWarmth() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1814 /* ARTIST 0x827055CC */);
    return muHeadlightWarmth * (1.0f / 255.0f);
}

f32 Vehicle::GetIndicatorBulbWarmth() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1822 /* ARTIST 0x82705644 */);
    return muIndicatorBulbWarmth * (1.0f / 255.0f);
}

// ---- effect-state bit predicates (mxEffectState @+7) ----
//   bit0 = horn, bit1 = left-indicator, bit2 = right-indicator, bit3 = headlights-flashed,
//   bit4 = alarm, bit5 = indicating-left, bit6 = indicating-right, bit7 = flashing-headlights
bool Vehicle::IsHornOn() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1715 /* ARTIST 0x8270514C */);
    return (mxEffectState & 0x01) != 0;
}



bool Vehicle::IsIndicatingLeft() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1764 /* ARTIST 0x82705344 */);
    return ((mxEffectState >> 5) & 1) != 0;
}

bool Vehicle::IsIndicatingRight() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1771 /* ARTIST 0x827053A4 */);
    return ((mxEffectState >> 6) & 1) != 0;
}

bool Vehicle::IsFlashingHeadlights() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1757 /* ARTIST 0x8274F394 */);
    return ((mxEffectState >> 7) & 1) != 0;
}

bool Vehicle::AreHeadlightsFlashed() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1743 /* ARTIST 0x8274F334 */);
    return ((mxEffectState >> 3) & 1) != 0;
}

bool Vehicle::AreBrakelightsOn() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1750 /* ARTIST 0x827052CC */);
    return miBrakelightState > 0;
}

// ---- crash/physical classifiers. IsCrashing/IsRecoveringFromSlam/IsBeingChecked test
// muCrashTrafficType (+0x01, `lbz r11,1`); IsExtremeSwerving/IsNormalPhysical test
// miPhysicalReason (+0x39). The IsPhysical() assert fires only on the hit path. ----
// =================================================================================================
// Vehicle::IsSympatheticallyCrashing  @0x82704B18 (52 insns) -- NOW ATTESTED, and the previous
// body read THE WRONG MEMBER.
//
// ⛔ THE FLAG THAT USED TO SIT HERE ("EXPORT HOLE -- the body is REASONED, not attested ...
// meSympCrashState is the only sympathetic-crash state field") EXPIRED, AND ITS GUESS WAS WRONG.
// 0x82704B18 has no per-function .json in .ida-exports (a real export hole), but the function IS
// in the image and GenerateDriverInputs' own `xrefs_from` names it, so its address is known and
// the bytes read straight out of ARTIST with tools/re/x360rd.py:
//
//   82704B30  lbz    r11, 5(r30)      \  mxFlags bit 0
//   82704B34  clrlwi r11, r11, 31      >  CGS_ASSERT( IsAlive() )        BrnTrafficVehicle.h:1202
//   82704B44  bne    -> 82704B64      /   (li r5,0x4B2; "IsAlive()" @0x820BA9C4)
//   82704B64  lbz    r11, 0x39(r30)   -- miPhysicalReason  <<-- THE MEMBER IT ACTUALLY READS
//   82704B68  cmplwi cr6, r11, 3      -- == E_PHYSICALREASON_SYMPATHETIC_CRASHING
//   82704B6C  bne    -> 82704BCC (li r3,0)
//   82704B70  lbz    r11, 5(r30) ; rlwinm 0,28,28   CGS_ASSERT( IsPhysical() )            .h:1205
//   82704B9C  lwz    r11, 0x40(r30) ; cmpwi -1      CGS_ASSERT( mSympCrashTarget.IsValid() ) .h:1206
//   82704BC4  li     r3, 1
//
// So it is the EXACT twin of IsExtremeSwerving (reason == 4) and IsNormalPhysical (reason == 5)
// twenty lines below, with one extra assert on the latched target at +0x40. Attested three ways:
// the immediate (`cmplwi 3`), the member offset (+0x39, matching this file's own static_assert),
// and all three baked assert strings read back out of .rdata --
// 0x820BA9C4 "IsAlive()", 0x820BA9B4 "IsPhysical()", 0x820BA9D0 "mSympCrashTarget.IsValid()",
// against the file string 0x820032A0 ".../BrnTrafficVehicle.h".
//
// ⭐⭐ WHY THIS MATTERED: this predicate is the FIRST test in GenerateDriverInputs' manoeuvre-NONE
// ladder (@0x82749584), so it decides every frame whether a physical car re-enters
// UpdateSympatheticCrashing. Reading meSympCrashState made it a LATCH -- nothing on any path
// clears that member (not the give-up arm, not StopVehicleBeingPhysical, not SetNotPhysical;
// only Vehicle::Construct seeds it) -- so a car that gave up re-entered the arm EVERY FRAME
// forever (measured: 629 consecutive frames for one car), and its SetTrafficNotCrashing re-posted
// an event every one of them. That is the "15,641 events in one drive" number: re-entry, not
// throughput.
// Reading miPhysicalReason makes the console's own three writes the state transitions they are:
//   UpdateExtremeSwerving / SafeRequestMakeVehiclePhysical  reason := 3  -> the arm ENGAGES
//   the give-up arm            (@0x8273D5EC)                reason := 5  -> falls through to
//                                                                          IsNormalPhysical ->
//                                                                          UpdateNormalPhysical ->
//                                                                          DriveTowardsTarget ->
//                                                                          ReturnPhysicalVehicleToTraffic
//   CrashVehicleForSympatheticCrashState (@0x8272BAC0)      reason := 0  -> the CRASHED early-send
// i.e. BOTH exits of the state machine already existed and both were unreachable.
// =================================================================================================
bool Vehicle::IsSympatheticallyCrashing() const
{
    // Same shape as IsExtremeSwerving below: `if (x == v) { asserts; return true; } return false;`
    // with the header's lines baked in (ARTIST 0x82704B50/0x82704B88/0x82704BB0).
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1202 /* ARTIST 0x82704B50 */);
    if (miPhysicalReason == 3)   // E_PHYSICALREASON_SYMPATHETIC_CRASHING
    {
        CGS_ASSERT_AT(IsPhysical(),
            "IsPhysical()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1205 /* ARTIST 0x82704B88 */);
        CGS_ASSERT_AT(static_cast<u32>(mSympCrashTarget) != 0xFFFFFFFFu,
            "mSympCrashTarget.IsValid()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1206 /* ARTIST 0x82704BB0 */);
        return true;
    }
    return false;
}

bool Vehicle::IsCrashing() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1183 /* ARTIST 0x82704AA8 */);
    if (muCrashTrafficType == 0)
    {
        CGS_ASSERT_AT(IsPhysical(),
            "IsPhysical()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1186 /* ARTIST 0x82704AE0 */);
        return true;
    }
    return false;
}

bool Vehicle::IsRecoveringFromSlam() const
{
    if (muCrashTrafficType == 3)
    {
        CGS_ASSERT_AT(IsPhysical(),
            "IsPhysical()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1243 /* ARTIST 0x82704CC4 */);
        return true;
    }
    return false;
}

bool Vehicle::IsExtremeSwerving() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1222 /* ARTIST 0x82704C20 */);
    if (miPhysicalReason == 4)
    {
        CGS_ASSERT_AT(IsPhysical(),
            "IsPhysical()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1225 /* ARTIST 0x82704C58 */);
        return true;
    }
    return false;
}

bool Vehicle::IsBeingChecked() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1258 /* ARTIST 0x82704D38 */);
    if (muCrashTrafficType == 1)
    {
        CGS_ASSERT_AT(IsPhysical(),
            "IsPhysical()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1261 /* ARTIST 0x82704D70 */);
        return true;
    }
    return false;
}

bool Vehicle::IsNormalPhysical() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1288 /* ARTIST 0x82704DE0 */);
    if (miPhysicalReason == 5)
    {
        CGS_ASSERT_AT(IsPhysical(),
            "IsPhysical()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1291 /* ARTIST 0x82704E18 */);
        return true;
    }
    return false;
}

s32 Vehicle::GetCurrentManoeuvrePhase() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 879 /* ARTIST 0x8270E740 */);
    CGS_ASSERT_AT(miManoeuvre >= E_MANOEUVRE_NONE,
        "miManoeuvre >= E_MANOEUVRE_NONE", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 880 /* ARTIST 0x8270E768 */);

    CGS_ASSERT_AT(miManoeuvre < E_MANOEUVRE_COUNT,
        "miManoeuvre < E_MANOEUVRE_COUNT", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 881 /* ARTIST 0x8270E794 */);

    // X360 returns the phase byte zero-extended (lbz with no extsb @0x8270E7A8).
    return static_cast<u8>(miManoeuvrePhase);
}

Vehicle::Manoeuvre Vehicle::GetCurrentManoeuvre() const
{
    return static_cast<Manoeuvre>(miManoeuvre);
}

// ---- single-lane vector setters: scalar input or ARTIST VecFloat input, as declared ----
void Vehicle::SetSteering(f32 lfValue)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 692);
    CGS_ASSERT_AT(lfValue == lfValue, "RwMath::IsValid( lfValue )", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 693);
    mPitch_Roll_Steering_WheelRot.mV.z = lfValue;
}

void Vehicle::SetWheelRot(VecFloat lfValue)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 700);
    // ARTIST @0x8270DFBC: rw::math::vpu::IsValid (vcmpeqfp128. lfValue,lfValue, all-true bit).
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lfValue),
        "RwMath::IsValid( lfValue )", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 701);
    mPitch_Roll_Steering_WheelRot.mV =
        __vrlimi(mPitch_Roll_Steering_WheelRot.mV, lfValue.mV, 1, 0);
}

void Vehicle::SetSwerveAmount(f32 lfValue)
{
    CGS_ASSERT(IsAlive(), "IsAlive()");
    CGS_ASSERT(lfValue == lfValue, "RwMath::IsValid( lfValue )");
    mSpeed_DistAcrossLane_SwerveAmount_W.mV.z = lfValue;
}

void Vehicle::SetSwerveTime(f32 lfValue)
{
    CGS_ASSERT(IsAlive(), "IsAlive()");
    mfSwerveTime = lfValue;
}

void Vehicle::SetTargetPos(Vector3 lTargetPos)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 734);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lTargetPos), "IsValid( lTargetPos )", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 735);
    mTargetPos = lTargetPos;
}

void Vehicle::SetLinearVelocity(Vector3 lLinearVelocity)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 752);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lLinearVelocity), "IsValid( lLinearVelocity )", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 753);
    mLinearVelocity = lLinearVelocity;
}

void Vehicle::SetPitch_Roll_Steering_WheelRot(Vector4 lValues)
{
    CGS_ASSERT(IsAlive(), "IsAlive()");
    CGS_ASSERT(lValues.mV.x == lValues.mV.x && lValues.mV.y == lValues.mV.y
                   && lValues.mV.z == lValues.mV.z && lValues.mV.w == lValues.mV.w,
               "RwMath::IsValid( lValues )");
    mPitch_Roll_Steering_WheelRot = lValues;
}

// ---- effect-state bit setters / togglers ----
void Vehicle::SetHornOn(bool lbOn)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1483 /* ARTIST 0x82704F34 */);
    if (lbOn)
    {
        mxEffectState |= 0x01;
    }
    else
    {
        mxEffectState &= 0xFE;
    }
}

// Vehicle::SetAlarmOn @0x8270FC10. Bit 0x10 of mxEffectState; turning the alarm ON also seeds
// mfIndicatorTimeToFlash (+0x34) = 0.4f; any change clears flash/indicators/horn.
void Vehicle::SetAlarmOn(bool lbOn)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1498);   // BrnTrafficVehicle.h:1498
    if (IsAlarmOn() != lbOn)
    {
        if (lbOn)
        {
            mxEffectState |= 0x10;
            mfIndicatorTimeToFlash = 0.4f;
        }
        else
        {
            mxEffectState &= 0xEF;
        }
        SetHeadlightsFlashed(false);
        SetLeftIndicatorOn(false);
        SetRightIndicatorOn(false);
        SetHornOn(false);
    }
}

void Vehicle::SetHeadlightsFlashed(bool lbOn)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1581 /* ARTIST 0x827050CC */);
    if (lbOn)
    {
        mxEffectState |= 0x08;
    }
    else
    {
        mxEffectState &= 0xF7;
    }
}

void Vehicle::SetLeftIndicatorOn(bool lbOn)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1533 /* ARTIST 0x82704FBC */);
    if (lbOn)
    {
        mxEffectState |= 0x02;
    }
    else
    {
        mxEffectState &= 0xFD;
    }
}

void Vehicle::SetRightIndicatorOn(bool lbOn)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1557 /* ARTIST 0x82705044 */);
    if (lbOn)
    {
        mxEffectState |= 0x04;
    }
    else
    {
        mxEffectState &= 0xFB;
    }
}

void Vehicle::ToggleLeftIndicatorOn()
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1548 /* ARTIST 0x8274F264 */);
    mxEffectState ^= 0x02;
}

void Vehicle::ToggleRightIndicatorOn()
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1572 /* ARTIST 0x8274F2CC */);
    mxEffectState ^= 0x04;
}

// Brakelight state is a signed [-6,6] hysteresis counter.
void Vehicle::SetBrakelightsOn(bool lbOn)
{
    CGS_ASSERT(IsAlive(), "IsAlive()");
    if (lbOn)
    {
        miBrakelightState = static_cast<s8>(miBrakelightState + 1);
        if (miBrakelightState > 0)
        {
            miBrakelightState = 6;
        }
    }
    else
    {
        miBrakelightState = static_cast<s8>(miBrakelightState - 1);
        if (miBrakelightState < 0)
        {
            miBrakelightState = -6;
        }
    }
}

void Vehicle::SetIndicatingLeft(bool lbOn)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1654 /* ARTIST 0x8270FCF8 */);
    CGS_ASSERT_AT(!IsIndicatingRight() || lbOn == false,
        "!IsIndicatingRight() || lbOn == false", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1655);
    if (IsIndicatingLeft() != lbOn)
    {
        if (lbOn)
        {
            mfIndicatorTimeToFlash = 0.2f;
            mxEffectState |= 0x20;
            SetLeftIndicatorOn(true);
        }
        else
        {
            mxEffectState &= 0xDF;
            SetLeftIndicatorOn(false);
        }
    }
}

void Vehicle::SetIndicatingRight(bool lbOn)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1684 /* ARTIST 0x8270FE28 */);
    CGS_ASSERT_AT(!IsIndicatingLeft() || lbOn == false,
        "!IsIndicatingLeft() || lbOn == false", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1685);
    if (IsIndicatingRight() != lbOn)
    {
        if (lbOn)
        {
            mfIndicatorTimeToFlash = 0.2f;
            mxEffectState |= 0x40;
            SetRightIndicatorOn(true);
        }
        else
        {
            mxEffectState &= 0xBF;
            SetRightIndicatorOn(false);
        }
    }
}

void Vehicle::SetPhysicalReason(s8 liReason)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1798 /* ARTIST 0x8270550C */);
    miPhysicalReason = liReason;
}

void Vehicle::SetSympatheticCrashTarget(CgsSceneManager::EntityId lEntityId)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1779 /* ARTIST 0x8270540C */);
    CGS_ASSERT_AT(static_cast<u32>(lEntityId) != 0xFFFFFFFF,
        "lEntityId.IsValid()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1780 /* ARTIST 0x82705430 */);
    mSympCrashTarget = lEntityId;
}

void Vehicle::SetOrphan()
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 968 /* ARTIST 0x8270EAFC */);
    mxFlags |= E_FLAG_ORPHAN;
}

void Vehicle::SetFrozen(bool lbFrozen)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1061 /* ARTIST 0x8270F654 */);
    CGS_ASSERT_AT(IsPhysical(),
        "IsPhysical()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1062 /* ARTIST 0x8270F680 */);
    if (lbFrozen)
    {
        mxFlags |= E_FLAG_FROZEN;
    }
    else
    {
        mxFlags &= 0xEF;
    }
}

void Vehicle::SetCurrentManoeuvre(Manoeuvre leManoeuvre)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 860);
    CGS_ASSERT_AT(static_cast<s32>(leManoeuvre) >= E_MANOEUVRE_NONE,
               "(int32_t)leManoeuvre >= E_MANOEUVRE_NONE", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 861);
    CGS_ASSERT_AT(static_cast<s32>(leManoeuvre) < E_MANOEUVRE_COUNT,
               "(int32_t)leManoeuvre < E_MANOEUVRE_COUNT", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 862);
    // ARTIST 0x8270E6D8..E0: the sign-extended int8_t member against the whole enum (no extsb
    // of the argument).
    if (miManoeuvre != leManoeuvre)
    {
        miManoeuvrePhase = 0;
    }
    miManoeuvre = static_cast<s8>(leManoeuvre);
    mfManoeuvreTime = 0.0f;
}

void Vehicle::SetCurrentManoeuvrePhase(s8 liPhase)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 890 /* ARTIST 0x8270E7FC */);
    CGS_ASSERT_AT(miManoeuvre >= E_MANOEUVRE_NONE,
        "miManoeuvre >= E_MANOEUVRE_NONE", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 891 /* ARTIST 0x8270E824 */);

    CGS_ASSERT_AT(miManoeuvre < E_MANOEUVRE_COUNT,
        "miManoeuvre < E_MANOEUVRE_COUNT", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 892 /* ARTIST 0x8270E850 */);

    miManoeuvrePhase = liPhase;
}

void Vehicle::SetWantsToExtremeSwerve(bool lbWants)
{
    if (lbWants)
    {
        if (GetCurrentManoeuvre() != E_MANOEUVRE_NONE)
        {
            return;
        }
        miManoeuvre = E_MANOEUVRE_EXTREME_SWERVE;
    }
    else
    {
        if (GetCurrentManoeuvre() != E_MANOEUVRE_EXTREME_SWERVE)
        {
            return;
        }
        miManoeuvre = E_MANOEUVRE_NONE;
    }
}

void Vehicle::StartGiveUpManoeuvre()
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 860 /* ARTIST 0x8271BAAC */);
    if (miManoeuvre != E_MANOEUVRE_GIVE_UP)
    {
        miManoeuvrePhase = 0;
    }
    mfManoeuvreTime = 0.0f;
    miManoeuvre = E_MANOEUVRE_GIVE_UP;
    mfIndicatorTimeToFlash = 0.40000001f;
    SetHeadlightsFlashed(false);
    SetLeftIndicatorOn(false);
    SetRightIndicatorOn(false);
}

// Physical-state transitions. Each keeps an mxFlags bit and the matching FastBitArray bit in
// the shared VehicleSoaData in lockstep, which is what the paired asserts enforce.
// The asserts are the header's own lines (ARTIST's assert file and lines, BrnTrafficVehicle.h).
void Vehicle::SetPhysical(s8 liPartsIndex, u32 luVehicle, VehicleSoaData& lSoaData)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1027);
    CGS_ASSERT_AT(!IsPhysical(), "!IsPhysical()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1028);
    CGS_ASSERT_AT(lSoaData.mAliveVehicles.IsBitSet(luVehicle),
                  "lSoaData.mAliveVehicles.IsBitSet( luVehicle )", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1029);
    CGS_ASSERT_AT(lSoaData.mPhysicalVehicles.IsBitSet(luVehicle) == IsPhysical(),
                  "lSoaData.mPhysicalVehicles.IsBitSet( luVehicle ) == IsPhysical()",
                  CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1030);
    CGS_ASSERT_AT(liPartsIndex >= 0, "liPartsIndex >= 0", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1031);

    mxFlags |= E_FLAG_PHYSICAL;
    lSoaData.mPhysicalVehicles.SetBit(luVehicle);
    miPhysicalPartsIndex = liPartsIndex;
}

void Vehicle::SetNotPhysical(u32 luVehicle, VehicleSoaData& lSoaData)
{
    CGS_ASSERT_AT(IsPhysical(), "IsPhysical()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1044);
    CGS_ASSERT_AT(lSoaData.mPhysicalVehicles.IsBitSet(luVehicle) == IsPhysical(),
                  "lSoaData.mPhysicalVehicles.IsBitSet( luVehicle ) == IsPhysical()",
                  CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1045);
    CGS_ASSERT_AT(miPhysicalPartsIndex >= 0, "miPhysicalPartsIndex >= 0", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1046);

    mxFlags &= 0xE7;
    lSoaData.mPhysicalVehicles.UnSetBit(luVehicle);
    miPhysicalPartsIndex = -1;
    miPhysicalReason = -1;
    muCrashTrafficType = static_cast<u8>(-1);
}

void Vehicle::SetDead(u32 luVehicle, VehicleSoaData& lSoaData)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 956);
    CGS_ASSERT_AT(lSoaData.mAliveVehicles.IsBitSet(luVehicle),
                  "lSoaData.mAliveVehicles.IsBitSet( luVehicle )", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 957);

    mxFlags &= 0xDE;
    lSoaData.mAliveVehicles.UnSetBit(luVehicle);
}

// ----------------------------------------------------------------------------
// Vehicle::SetCollidable @0x8271BB30 -- the COLLISION twin of SetHasEntity below, and the
// blocker that kept TrafficEntityModule::UpdateCollidableVehicles out of the tree.
//
// Store map off the asm:
//   set   arm 0x82731xxx..: `*(this+5) |= 4`   then  field |= mask   at soa+160+8*(idx>>6)
//   clear arm 0x82732530..: `*(this+5) &= ~4`  then  field &= ~mask  (`v70 = a4 + 160`)
// soa+160 is mCollidableVehicles, the third FastBitArray<601> member (0/80/160/240 = alive /
// withEntities / collidable / physical, and 0x282D0+0xA0 == the 0x506E*8 field base the
// caller's own out-of-sync check reads).
//
// The iterator, not an index: r5 is a FastBitArray<600>::Iterator by reference. miIndex is the
// vehicle index, mxMask is the precomputed 1<<(miIndex&63), and the console ORs/ANDCs THAT
// mask rather than recomputing it. SetBit/UnSetBit(miIndex) is value-identical --
// Iterator::Advance maintains mxMask as exactly 1<<(miIndex%64) -- so the bit math is written
// through the container's own named API here and the iterator supplies the index.
//
// The four "Index N is out of range (max bits: 600)" CgsFastBitArray.h asserts the asm carries
// (h:235/374/415/442/463) are the container's own inlined bounds checks, which this tree's
// FastBitArray deliberately does not reproduce; the ONE bound that is not the container's --
// the caller-visible `miIndex < KU_MAX_TOTAL_TRAFFIC` -- is kept.
// ----------------------------------------------------------------------------
void Vehicle::SetCollidable(bool lbCollidable,
                            const CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator& lrVehicleIt,
                            VehicleSoaData& lSoaData)
{
    const u32 luVehicle = static_cast<u32>(lrVehicleIt.GetIndex());
    CGS_ASSERT(luVehicle < 600u, "luIndex < KU_MAX_TOTAL_TRAFFIC");

    // 0x8271BE4C-ish: the SoA bit and the flag must agree BEFORE the write (the console's
    // `((field & mask) != 0) != ((mxFlags >> 2) & 1)` tripwire).
    CGS_ASSERT(lSoaData.mCollidableVehicles.IsBitSet(luVehicle) == IsCollidable(),
               "lSoaData.mCollidableVehicles.IsBitSet( luVehicle ) == IsCollidable()");

    if (lbCollidable)
    {
        CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1008);
        CGS_ASSERT(lSoaData.mAliveVehicles.IsBitSet(luVehicle),
                   "lSoaData.mAliveVehicles.IsBitSet( luVehicle )");

        mxFlags |= static_cast<u8>(E_FLAG_COLLIDABLE);
        lSoaData.mCollidableVehicles.SetBit(luVehicle);
    }
    else
    {
        // `andi.` clears only bit 2; unlike SetDead / SetNotPhysical this arm touches no
        // other flag, and it does NOT assert IsAlive() -- the console clears the collision
        // state of a vehicle that is on its way out.
        mxFlags &= static_cast<u8>(~static_cast<u8>(E_FLAG_COLLIDABLE));
        lSoaData.mCollidableVehicles.UnSetBit(luVehicle);
    }
}

// Vehicle::SetHasEntity @0x8270EB38 -- the scene-entity twin of SetPhysical/SetDead above.
// Store map off the asm: mxFlags at this+0x05 (`ori 2` / `andi. 0xFD`), and the mutated
// array is lSoaData + 0x50 == mVehiclesWithEntities, the second FastBitArray<601> member.
//
// The first assert's polarity is the opposite of what the branch looks like: the console
// branches around FireAssert on `bne` @0x8270EB68, so the condition is the baked string's
// `HasEntity() != lbHasEntity`. Transcribing the branch instead inverts it.
//
// The four "Index N is out of range (max bits: 600)" asserts the asm carries
// (CgsFastBitArray.h:396/:431/:452) are the container's own inlined bounds checks, which this
// tree's FastBitArray deliberately does not reproduce. No behaviour is dropped.
void Vehicle::SetHasEntity(bool lbHasEntity, u32 luVehicle, VehicleSoaData& lSoaData)
{
    CGS_ASSERT_AT(HasEntity() != lbHasEntity, "HasEntity() != lbHasEntity",
                  CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 979);
    CGS_ASSERT_AT(lSoaData.mVehiclesWithEntities.IsBitSet(luVehicle) == HasEntity(),
                  "lSoaData.mVehiclesWithEntities.IsBitSet( luVehicle ) == HasEntity()",
                  CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 980);

    if (lbHasEntity)
    {
        CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 984);
        CGS_ASSERT_AT(lSoaData.mAliveVehicles.IsBitSet(luVehicle),
                      "lSoaData.mAliveVehicles.IsBitSet( luVehicle )", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 985);

        mxFlags |= E_FLAG_HASENTITY;
        lSoaData.mVehiclesWithEntities.SetBit(luVehicle);
    }
    else
    {
        // `andi. r11, r11, 0xFD` clears only bit 1. Unlike SetDead / SetNotPhysical above,
        // this arm touches no other flag.
        mxFlags &= static_cast<u8>(~static_cast<u8>(E_FLAG_HASENTITY));
        lSoaData.mVehiclesWithEntities.UnSetBit(luVehicle);
    }
}

// Vehicle::GetCabIndex @0x8270E4C8, DWARF BrnTrafficVehicle.h:339. Assert then one
// `lhz 2(this)`. muOtherHalfIndex is the TRAILER's view of the pair; the cab's twin
// accessor GetTrailerIndex (DWARF :338) reads the same member and is not landed here.
u16 Vehicle::GetCabIndex() const
{
    CGS_ASSERT_AT(IsOfTrailerSpecies(),
        "IsOfTrailerSpecies()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 778 /* ARTIST 0x8270E4F4 */);   // BrnTrafficVehicle.h:778
    return muOtherHalfIndex;
}

// Vehicle::DetachArticulation @0x8270F6C8 (151 insns). Breaks a cab/trailer pair. The 151
// instructions are almost entirely the two inlined CgsFastBitArray range asserts (h:396 for
// the IsBitSet and h:452 for the UnSetBit, each streaming "Index N is out of range (max bits:
// 600)"); the work is four lines. `a3 + 320` is lSoaData + 0x140 == mArticulatedVehicles, the
// fourth 80-byte set. Landed 2026-08-28 -- it is the third and last named blocker on
// TrafficEntityModule::RemoveVehicle @0x8272E370, the junction-FUP relief valve; it is also
// cited by _wT1_01.cpp, _wT2_01.cpp and BrnTrafficEntityModule_KillDyingVehicleEntities.cpp.
// No live caller yet, so this changes nothing today.
void Vehicle::DetachArticulation(u32 luVehicle, VehicleSoaData& lSoaData)
{
    CGS_ASSERT_AT(muOtherHalfIndex != static_cast<u16>(KU_INVALID_VEHICLE),
                  "muOtherHalfIndex != KU_INVALID_VEHICLE", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1079);
    CGS_ASSERT_AT(lSoaData.mArticulatedVehicles.IsBitSet(luVehicle),
                  "lSoaData.mArticulatedVehicles.IsBitSet( luVehicle )", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1080);

    muOtherHalfIndex = static_cast<u16>(KU_INVALID_VEHICLE);   // `li r11,-1 ; sth r11,2(r15)`
    lSoaData.mArticulatedVehicles.UnSetBit(luVehicle);
}

// Vehicle::GetTrailerIndex @0x8270E468, DWARF BrnTrafficVehicle.h:338. GetCabIndex's twin:
// the same `lhz 2(this)` behind the MIRRORED assert -- IsOfStandardSpecies(), baked at header
// line 0x302 == 770. Only a cab may ask for its trailer. Landed 2026-08-28: it was named as
// the blocker by three separate park notes (_wT3_01.cpp:225, _wT3_04.cpp:44, _wT2_01.cpp:611)
// and by TrafficEntityModule::RemoveVehicle @0x8272E370, and it is twenty-three instructions.
u16 Vehicle::GetTrailerIndex() const
{
    CGS_ASSERT_AT(IsOfStandardSpecies(),
        "IsOfStandardSpecies()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 770 /* ARTIST 0x8270E494 */);  // BrnTrafficVehicle.h:770
    return muOtherHalfIndex;
}

// SetFlashingHeadlights (X360 @0x827536D0). The asm inlines
// CgsNumeric::Random::RandomUInt() (muSeed >> 32, then muSeed = muSeed * 0x5851F42D4C957F2D
// + 1 @0x827537D0..E4) and the unsigned %3 reduction (mulhwu 0xAAAAAAAB @0x827537E8). The
// IsAlive assert inside the inlined IsFlashingHeadlights() is baked at header line 0x6DD.
void Vehicle::SetFlashingHeadlights(bool lbOn, CgsNumeric::Random* lpRand)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1622 /* ARTIST 0x8275370C */);
    CGS_ASSERT_AT(lpRand != 0,
        "lpRand", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1623 /* ARTIST 0x82753730 */);

    if (IsFlashingHeadlights() != lbOn)
    {
        if (lbOn)
        {
            mfHeadlightTimeToFlash = 0.0f;
            mxEffectState |= 0x80;
            muHeadlightFlashState = 0;
            muHeadlightFlashPattern = static_cast<u8>(lpRand->RandomUInt() % 3);
            SetHeadlightsFlashed(false);
        }
        else
        {
            mxEffectState &= 0x7F;
            SetHeadlightsFlashed(false);
        }
    }
}

// CopyEffectsFromCab (X360 @0x82704E50): a trailer mirrors its cab's effect
// state byte and brakelight counter so its lights stay in sync.
void Vehicle::CopyEffectsFromCab(const Vehicle* lpCab)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1419 /* ARTIST 0x82704E84 */);
    CGS_ASSERT_AT(IsOfTrailerSpecies(),
        "IsOfTrailerSpecies()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1420 /* ARTIST 0x82704EB0 */);
    CGS_ASSERT_AT(lpCab != 0,
        "lpCab", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1421 /* ARTIST 0x82704ED4 */);

    mxEffectState = lpCab->mxEffectState;
    miBrakelightState = lpCab->miBrakelightState;
}

// Layout pins. NEVER CALLED -- static member functions so offsetof() reaches the private
// members. Absolute offsets are safe here because Axle, VehicleAxles and Vehicle are
// POINTER-FREE (lane registers, bytes, floats, one EntityId, one enum), so widening a host
// pointer cannot move anything and the console offsets are the host offsets. Sources:
//   Vehicle::Construct          @0x82752080  5 / 0x44 / 7 / 0x4C / 2 / 1 / 0x40 / 0x48
//   Vehicle::InitialiseAsStatic @0x827567F0  0 / 4 / 8 / 0xC / 0xE / 0xF / 0x10 / 0x20 /
//                                            0x38 / 0x39 / 0x3A / 0x3C / 0x50
//   Vehicle::GetPhysicalPartsIndex @0x8270F928 -> 6
//   Vehicle::GetIndicatorBulbWarmth @0x82705618 -> 0xD
//   Vehicle::SetFlashingHeadlights @0x827536D0 -> 0x30
//   Vehicle::SetIndicatingLeft     @0x8270FCF8 -> 0x34
//   Vehicle::SetCurrentManoeuvrePhase @0x8270E7C8 -> 0x3B
//   Vehicle::SetCurrentManoeuvre   @0x8270E648 -> 0x60
//   Vehicle::GetTargetPos          @0x8270E200 -> 0x70
//   VehicleAxles::SetFromVehicleTransform @0x82756738 -> 0/0x10/0x20/0x30 within the pair
// sizeof: the LegacySrc CheckClassSize<> guards pin Axle at 32 and VehicleAxles at 64;
// Vehicle at 128 comes from TrafficEntityModule::Construct's per-type walk stride.
void Axle::_AssertLayout()
{
    CGS_STATIC_ASSERT((offsetof(Axle, mPosAndWheelRadius) == 0x00), "Axle::mPosAndWheelRadius");
    CGS_STATIC_ASSERT((offsetof(Axle, mUpAndDebug) == 0x10), "Axle::mUpAndDebug");
    CGS_STATIC_ASSERT((sizeof(Axle) == 32), "sizeof(Axle)");
}

void VehicleAxles::_AssertLayout()
{
    CGS_STATIC_ASSERT((offsetof(VehicleAxles, mFrontAxle) == 0x00), "VehicleAxles::mFrontAxle");
    CGS_STATIC_ASSERT((offsetof(VehicleAxles, mBackAxle) == 0x20), "VehicleAxles::mBackAxle");
    CGS_STATIC_ASSERT((sizeof(VehicleAxles) == 64), "sizeof(VehicleAxles)");
}

void Vehicle::_AssertLayout()
{
    CGS_STATIC_ASSERT((offsetof(Vehicle, muVehicleType) == 0x00), "muVehicleType");
    CGS_STATIC_ASSERT((offsetof(Vehicle, muCrashTrafficType) == 0x01), "muCrashTrafficType");
    CGS_STATIC_ASSERT((offsetof(Vehicle, muOtherHalfIndex) == 0x02), "muOtherHalfIndex");
    CGS_STATIC_ASSERT((offsetof(Vehicle, muSpecies) == 0x04), "muSpecies");
    CGS_STATIC_ASSERT((offsetof(Vehicle, mxFlags) == 0x05), "mxFlags");
    CGS_STATIC_ASSERT((offsetof(Vehicle, miPhysicalPartsIndex) == 0x06), "miPhysicalPartsIndex");
    CGS_STATIC_ASSERT((offsetof(Vehicle, mxEffectState) == 0x07), "mxEffectState");
    CGS_STATIC_ASSERT((offsetof(Vehicle, mfSwerveTime) == 0x08), "mfSwerveTime");
    CGS_STATIC_ASSERT((offsetof(Vehicle, muHeadlightWarmth) == 0x0C), "muHeadlightWarmth");
    CGS_STATIC_ASSERT((offsetof(Vehicle, muIndicatorBulbWarmth) == 0x0D), "muIndicatorBulbWarmth");
    CGS_STATIC_ASSERT((offsetof(Vehicle, muHeadlightFlashPattern) == 0x0E), "muHeadlightFlashPattern");
    CGS_STATIC_ASSERT((offsetof(Vehicle, muHeadlightFlashState) == 0x0F), "muHeadlightFlashState");
    CGS_STATIC_ASSERT((offsetof(Vehicle, mSpeed_DistAcrossLane_SwerveAmount_W) == 0x10), "mSpeed_...");
    CGS_STATIC_ASSERT((offsetof(Vehicle, mPitch_Roll_Steering_WheelRot) == 0x20), "mPitch_...");
    CGS_STATIC_ASSERT((offsetof(Vehicle, mfHeadlightTimeToFlash) == 0x30), "mfHeadlightTimeToFlash");
    CGS_STATIC_ASSERT((offsetof(Vehicle, mfIndicatorTimeToFlash) == 0x34), "mfIndicatorTimeToFlash");
    CGS_STATIC_ASSERT((offsetof(Vehicle, miBrakelightState) == 0x38), "miBrakelightState");
    CGS_STATIC_ASSERT((offsetof(Vehicle, miPhysicalReason) == 0x39), "miPhysicalReason");
    CGS_STATIC_ASSERT((offsetof(Vehicle, miManoeuvre) == 0x3A), "miManoeuvre");
    CGS_STATIC_ASSERT((offsetof(Vehicle, miManoeuvrePhase) == 0x3B), "miManoeuvrePhase");
    CGS_STATIC_ASSERT((offsetof(Vehicle, mfRandomVal) == 0x3C), "mfRandomVal");
    CGS_STATIC_ASSERT((offsetof(Vehicle, mSympCrashTarget) == 0x40), "mSympCrashTarget");
    CGS_STATIC_ASSERT((offsetof(Vehicle, mfPhysicalTime) == 0x44), "mfPhysicalTime");
    CGS_STATIC_ASSERT((offsetof(Vehicle, meSympCrashState) == 0x48), "meSympCrashState");
    CGS_STATIC_ASSERT((offsetof(Vehicle, mfSympCrashTime) == 0x4C), "mfSympCrashTime");
    CGS_STATIC_ASSERT((offsetof(Vehicle, mLinearVelocity) == 0x50), "mLinearVelocity");
    CGS_STATIC_ASSERT((offsetof(Vehicle, mfManoeuvreTime) == 0x60), "mfManoeuvreTime");
    CGS_STATIC_ASSERT((offsetof(Vehicle, mTargetPos) == 0x70), "mTargetPos");
    CGS_STATIC_ASSERT((sizeof(Vehicle) == 128), "sizeof(Vehicle)");
}
}

#undef CGS_ARTIST_FILE
