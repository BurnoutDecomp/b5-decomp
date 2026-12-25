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
// ARTIST 0x82CD2510..0x82CD2530 runs these headers' constants before KF_AXLE_LINE_TEST_HALF_HEIGHT (0x82CD2534).
#include "GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h"
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h"

#define CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE "..\\..\\..\\GameSource\\World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.cpp"
#define CGS_ARTIST_ASSERT_SOURCE_TRAFFIC \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\" "../World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.cpp"

namespace BrnTraffic
{
namespace
{
// DWARF BrnTrafficVehicle.cpp:34 / :37 / :38 / :39 / :40 / :43, in this order = ARTIST's _cinit slots 0x82CD2534 .. 0x82CD2540
// (unity BrnTrafficUnity2): the three VecFloat splats and the two `lhs` floats they are built from.
//   :34 slot 2534, init 0x82C67A08: lfs 0x82004A20 (10.0) ; lvewx ; vspltw [0x8300D270]
//   :37 / :38 plain .rdata floats 0x820C103C (1e-8) / 0x820C1040 (1e-5), read through memory by the next two initialisers
//   :39 slot 2538, init 0x82C67A30 [0x8300D1F0]; :40 slot 253C, init 0x82C67A50 [0x8300D420]
//   :43 slot 2540, init 0x82C67A70: lfs 0x820C3864 (2.5e-5) ; splat [0x8300D210]
const VecFloat KF_AXLE_LINE_TEST_HALF_HEIGHT(10.0f);
const f32 KF_TRIANGLE_INTERSECT_EPSILONlhs = 1.0e-8f;
const f32 KF_TRIANGLE_INTERSECT_EDGE_EPSILONlhs = 1.0e-5f;
const VecFloat KF_TRIANGLE_INTERSECT_EPSILON(KF_TRIANGLE_INTERSECT_EPSILONlhs);
const VecFloat KF_TRIANGLE_INTERSECT_EDGE_EPSILON(KF_TRIANGLE_INTERSECT_EDGE_EPSILONlhs);
const VecFloat KF_MIN_CORRECTION_DIST_SQ(2.5e-5f);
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

}

// DWARF BrnTrafficVehicle.cpp:58.
void Axle::Initialise()
{
    mPosAndWheelRadius.SetZero();
    mUpAndDebug.SetVector(rw::math::vpu::GetVector3_YAxis());
}

// DWARF BrnTrafficVehicle.cpp:85, ARTIST 0x82751F30: where a line segment crosses a triangle. The position and the normal
// are always written; the result (RwBool, unsigned: both callers test it with cmplwi) says whether they are of use.
u32 _TriangleLineSegIntersect(Vector3 v0, Vector3 v1, Vector3 v2, Vector3 lineStart, Vector3 lineDelta,
                              Vector3& position, Vector3& triNormal)
{
    VecFloat det, u, v;
    Vector3 edge1 = v1 - v0;
    Vector3 edge2 = v2 - v0;
    Vector3 tVec, pVec, qVec;
    VecFloat lo, hi;

    pVec = rw::math::vpu::Cross(lineDelta, edge2);
    det = rw::math::vpu::Dot(edge1, pVec);
    rw::math::vpu::MaskScalar detValid = rw::math::vpu::CompGreaterThan(det, KF_TRIANGLE_INTERSECT_EPSILON);

    // ARTIST 0x82751F58 reads KF_TRIANGLE_INTERSECT_EPSILON (0x8300D1F0) for the edge tolerance too.
    lo = -det * KF_TRIANGLE_INTERSECT_EPSILON;
    hi = det - lo;

    tVec = lineStart - v0;
    u = rw::math::vpu::Dot(tVec, pVec);
    rw::math::vpu::MaskScalar uValid = rw::math::vpu::And(rw::math::vpu::CompGreaterEqual(u, lo), rw::math::vpu::CompLessEqual(u, hi));

    qVec = rw::math::vpu::Cross(tVec, edge1);
    v = rw::math::vpu::Dot(lineDelta, qVec);
    rw::math::vpu::MaskScalar vValid = rw::math::vpu::And(rw::math::vpu::CompGreaterEqual(v, lo), rw::math::vpu::CompLessEqual(u + v, hi));

    VecFloat t = rw::math::vpu::Dot(edge2, qVec);
    rw::math::vpu::MaskScalar tValid = rw::math::vpu::And(rw::math::vpu::CompGreaterEqual(t, lo), rw::math::vpu::CompLessEqual(t, hi));

    rw::math::vpu::MaskScalar intersects = rw::math::vpu::And(rw::math::vpu::And(uValid, vValid), rw::math::vpu::And(detValid, tValid));

    VecFloat invDet = rw::math::vpu::Reciprocal(det);
    VecFloat lineParam = t * invDet;

    position = lineStart + lineDelta * lineParam;
    triNormal = rw::math::vpu::Normalize(rw::math::vpu::Cross(v0 - v1, v0 - v2));

    return intersects.GetBool();
}

// DWARF BrnTrafficVehicle.cpp:156, ARTIST 0x8275EB50: move the axle onto the lane quad between two rungs.
bool Axle::TryIntersectWithLane(const LaneRung& lRung0, const LaneRung& lRung1)
{
    Vector3 lLineTop;
    Vector3 lLineBottom;
    Vector3 lLineDelta;
    Vector3 lCorner0;
    Vector3 lCorner1;
    Vector3 lCorner2;
    Vector3 lCorner3;
    Vector3 lNewPos;
    Vector3 lNormal;

    lLineTop = mPosAndWheelRadius.GetVector3() + GetUp() * KF_AXLE_LINE_TEST_HALF_HEIGHT;
    lLineBottom = mPosAndWheelRadius.GetVector3() - GetUp() * KF_AXLE_LINE_TEST_HALF_HEIGHT;
    lLineDelta = lLineBottom - lLineTop;

    lCorner0 = lRung0.maPoints[0];
    lCorner1 = lRung0.maPoints[1];
    lCorner2 = lRung1.maPoints[0];
    lCorner3 = lRung1.maPoints[1];

    if (!_TriangleLineSegIntersect(lCorner0, lCorner3, lCorner1, lLineTop, lLineDelta, lNewPos, lNormal))
    {
        if (!_TriangleLineSegIntersect(lCorner0, lCorner2, lCorner3, lLineTop, lLineDelta, lNewPos, lNormal))
        {
            return false;
        }
    }

    // A correction under KF_MIN_CORRECTION_DIST_SQ keeps the old position.
    const Vector3 lOldPos = mPosAndWheelRadius.GetVector3();
    const Vector3 lDiff = lNewPos - lOldPos;
    const VecFloat lfDistSq = rw::math::vpu::MagnitudeSquared(lDiff);
    mPosAndWheelRadius.SetVector3(rw::math::vpu::Select(rw::math::vpu::CompGreaterThan(lfDistSq, KF_MIN_CORRECTION_DIST_SQ), lNewPos, lOldPos));

    CGS_ASSERT_STREAM_AT(BrnMath::IsNormal(lNormal),
                         "Non unit-length normal returned from line-tri intersection: " << lNormal, CGS_ARTIST_FILE, 200);
    CGS_ASSERT_STREAM_AT(lNormal.GetY() > 0.0f,
                         "Upside-down normal being returned from axle-lane intersection " << lNormal, CGS_ARTIST_FILE, 201);
    SetUp(lNormal);
    return true;
}

// DWARF BrnTrafficVehicle.cpp:222, ARTIST 0x8275ED98: move the axle along its up vector onto the plane of the lane quad,
// and take the lane normal as the new up vector.
void Axle::ForceIntersectWithLane(const LaneRung& lRung0, const LaneRung& lRung1)
{
    Vector3 lCorner0;
    Vector3 lCorner1;
    Vector3 lCorner2;
    Vector3 lEdge0;
    Vector3 lEdge1;
    Vector3 lNormal;
    VecFloat lPlaneDist;
    VecFloat lfIsectParam;
    Vector3 lOldPos;
    Vector3 lNewPos;

    lCorner0 = lRung0.maPoints[0];
    lCorner1 = lRung0.maPoints[1];
    lCorner2 = lRung1.maPoints[1];

    lEdge0 = lCorner1 - lCorner0;
    lEdge1 = lCorner2 - lCorner0;
    lNormal = rw::math::vpu::Normalize(rw::math::vpu::Cross(lEdge1, lEdge0));

    CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lNormal),
                         "Invalid normal on lane: " << lNormal << ". e0 = " << lEdge0 << ", e1 = " << lEdge1
                             << "\nv0 = " << lCorner0 << "\nv1 = " << lCorner1 << "\nv2 = " << lCorner2,
                         CGS_ARTIST_FILE, 244);
    CGS_ASSERT_STREAM_AT(lNormal.GetY() > 0.0f,
                         "Upside-down normal being returned from forced axle-lane intersection " << lNormal
                             << "\nv0 = " << lCorner0 << "\nv1 = " << lCorner1 << "\nv2 = " << lCorner2
                             << "\ne0 = " << lEdge0 << "\ne1 = " << lEdge1,
                         CGS_ARTIST_FILE, 245);

    lPlaneDist = rw::math::vpu::Dot(lNormal, lCorner0);
    CGS_ASSERT_STREAM_AT(!rw::math::vpu::IsZero(rw::math::vpu::Dot(GetUp(), lNormal)),
                         "Traffic vehicle has axle at right angles to the lane. mUp = " << GetUp()
                             << ". lNormal = " << lNormal,
                         CGS_ARTIST_FILE, 250);

    lOldPos = mPosAndWheelRadius.GetVector3();
    lfIsectParam = (lPlaneDist - rw::math::vpu::Dot(lNormal, lOldPos)) * rw::math::vpu::ReciprocalFast(rw::math::vpu::Dot(lNormal, GetUp()));
    lNewPos = lOldPos + GetUp() * lfIsectParam;

    mPosAndWheelRadius.SetVector3(lNewPos);
    SetUp(lNormal);
}

Vector3 Vehicle::CalcTowBarPos(Matrix44Affine::InParam lTransform, const VehicleTypeRuntime* lpTypeRuntime) const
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
        "lpParam", CGS_ARTIST_ASSERT_SOURCE_TRAFFIC, 284 /* ARTIST 0x8275F300 */);
    CGS_ASSERT_AT(lpapHulls != 0,
        "lpapHulls", CGS_ARTIST_ASSERT_SOURCE_TRAFFIC, 285 /* ARTIST 0x8275F324 */);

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
void VehicleAxles::SetFromVehicleTransform(Matrix44Affine::InParam lTransform,
                                           const VehicleTypeRuntime* lpVehicleTypeRuntime,
                                           const VehicleTypeUpdateData* lpVehicleTypeUpdate)
{
    const Vector3 lFrontAxlePos =
        lTransform.Pos() + lTransform.At() * lpVehicleTypeRuntime->GetForwardAxleOffset();
    const Vector3 lBackAxlePos =
        lTransform.Pos() + lTransform.At() * lpVehicleTypeRuntime->GetBackAxleOffset();

    mFrontAxle.mPosAndWheelRadius.SetVector3(lFrontAxlePos);
    mBackAxle.mPosAndWheelRadius.SetVector3(lBackAxlePos);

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

    mfRandomVal   = lfRandomVal;
    muSpecies     = E_SPECIES_STANDARD;
    muVehicleType = static_cast<u8>(luVehicleType);

    const Vector3 lFrontAxlePos =
        lParamPos - lParamDirection * KF_VEHICLE_START_DISTANCE_FROM_TARGET;
    const Vector3 lBackAxlePos =
        lFrontAxlePos
        - lParamDirection * (lpVehicleTypeRuntime->GetForwardAxleOffset()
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

    UpdateMatrix(lpAxles, lOutMatrix, lpVehicleTypeRuntime,
                 rw::math::vpu::GetVector3_YAxis());

    mxEffectState           = 0;
    muHeadlightWarmth       = 0xFF;
    muHeadlightFlashPattern = PatternGenerator::E_HEADLIGHTFLASH_COUNT;
    muHeadlightFlashState   = 0xFF;
    miBrakelightState       = 0;
    miPhysicalReason        = -1;

    mPitch_Roll_Steering_WheelRot.SetZero();
    {
        const Vector4 lAggregateValue(lfSpeed, lfDistAcrossLane, 0.0f, 0.0f);
        mSpeed_DistAcrossLane_SwerveAmount_W = lAggregateValue;
    }

    mLinearVelocity  = lOutMatrix.At() * mSpeed_DistAcrossLane_SwerveAmount_W.GetX();
    miManoeuvre      = E_MANOEUVRE_NONE;
    mfSwerveTime     = 0.0f;
    muOtherHalfIndex = luTrailerIndex;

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

    mLinearVelocity = lTransform.At() * mSpeed_DistAcrossLane_SwerveAmount_W.GetX();

    miManoeuvre = E_MANOEUVRE_NONE;
    mfSwerveTime = 0.0f;
    muOtherHalfIndex = static_cast<u16>(KU_INVALID_VEHICLE);
    muCrashTrafficType = static_cast<u8>(BrnPhysics::Vehicle::eCrashTrafficType_Invalid);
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
    mLinearVelocity = lOutMatrix.At() * mSpeed_DistAcrossLane_SwerveAmount_W.GetX();
    miManoeuvre = E_MANOEUVRE_NONE;
    muOtherHalfIndex = luCabIndex;
    mfSwerveTime = 0.0f;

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

// DWARF BrnTrafficVehicle.h:1440, ARTIST 0x82757768: rebuild the transform from the two axles.
void Vehicle::UpdateMatrix(const VehicleAxles* lpAxles,
                           Matrix44Affine& lOutMatrix,
                           const VehicleTypeRuntime* lpVehicleTypeRuntime,
                           Vector3 lOldUp)
{
    Vector3 lAt;
    Vector3 lUp;
    Vector3 lRight;
    Vector3 lPos;

    CGS_ASSERT_AT(lpAxles != 0, "lpAxles", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1447);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lOldUp), "IsValid(lOldUp)", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1448);

    const Vector3& lFrontAxlePos = lpAxles->mFrontAxle.mPosAndWheelRadius.GetVector3();
    const Vector3& lBackAxlePos = lpAxles->mBackAxle.mPosAndWheelRadius.GetVector3();
    lAt = lFrontAxlePos - lBackAxlePos;
    CGS_ASSERT_STREAM_AT(!rw::math::vpu::IsZero(lAt),
                         "Bad AT vector in traffic. Vehicle type = " << muVehicleType << ", front axle = " << lFrontAxlePos
                             << ", back axle = " << lBackAxlePos,
                         CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1454);

    lAt = rw::math::vpu::Normalize(lAt);
    const Vector3 lFrontAxleDiff = lAt * lpVehicleTypeRuntime->GetForwardAxleOffset();
    lPos = lFrontAxlePos - lFrontAxleDiff;

    lUp = rw::math::vpu::Normalize(lpAxles->mFrontAxle.GetUp() + lpAxles->mBackAxle.GetUp()
                                   + lOldUp * KF_VEHICLE_UPDATE_MATRIX_OLD_UP_FACTOR);
    CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lUp),
                         "Invalid UP calculating traffic matrix: " << lUp << " (front axle UP = " << lpAxles->mFrontAxle.GetUp()
                             << ", rear axle UP = " << lpAxles->mBackAxle.GetUp() << " )",
                         CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1461);

    lRight = rw::math::vpu::Normalize(rw::math::vpu::Cross(lUp, lAt));
    lUp = rw::math::vpu::Normalize(rw::math::vpu::Cross(lAt, lRight));
    lOutMatrix.Set(lRight, lUp, lAt, lPos);
    CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lOutMatrix), "Invalid traffic vehicle transform: " << lOutMatrix,
                         CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1470);

    mLinearVelocity = lAt * GetSpeed();
}

// Front-axle position bridge (X360 @0x82753428): one vmaddfp pushing the articulation point
// forward along At() by (forward axle offset - trailer pivot), after a per-row NaN check.
Vector3 Vehicle::CalcFrontAxlePos(Matrix44Affine::InParam lTransform,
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
    bool lbIndicatorsOn = false;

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
        lbIndicatorsOn = IsLeftIndicatorOn();
    }
    else if (GetCurrentManoeuvre() == E_MANOEUVRE_GIVE_UP)
    {
        mfIndicatorTimeToFlash -= lfTimeDelta;
        if (mfIndicatorTimeToFlash < 0.0f)
        {
            mfIndicatorTimeToFlash += KF_VEHICLE_MAX_INDICATOR_FLASH_TIME;
            mxEffectState ^= KX_EFFECT_HAZARD_TOGGLE_MASK;
        }
        lbIndicatorsOn = IsLeftIndicatorOn();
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

    s32 liHeadlightWarmth = muHeadlightWarmth;
    if (AreHeadlightsFlashed())
    {
        liHeadlightWarmth = BrnMath::IntMax(liHeadlightWarmth - liBulbWarmthDelta, 0);
    }
    else
    {
        liHeadlightWarmth = BrnMath::IntMin(liHeadlightWarmth + liBulbWarmthDelta, 255);
    }
    muHeadlightWarmth = static_cast<u8>(liHeadlightWarmth);

    s32 liIndicatorWarmth = muIndicatorBulbWarmth;
    if (lbIndicatorsOn
        || (IsIndicatingLeft() && IsLeftIndicatorOn())
        || (IsIndicatingRight() && IsRightIndicatorOn()))
    {
        liIndicatorWarmth = BrnMath::IntMin(liIndicatorWarmth + liBulbWarmthDelta, 255);
    }
    else
    {
        liIndicatorWarmth = BrnMath::IntMax(liIndicatorWarmth - liBulbWarmthDelta, 0);
    }
    muIndicatorBulbWarmth = static_cast<u8>(liIndicatorWarmth);
}

// GetPhysicalTime / GetManoeuvreTime / AddPhysicalTime / AddManoeuvreTime / ResetManoeuvreTime: header-inline
// (BrnTrafficVehicle.h); ARTIST has no function for any of them.

// ---- effect-state bit predicates (mxEffectState @+7) ----


// ---- crash/physical classifiers. IsCrashing/IsRecoveringFromSlam/IsBeingChecked test
// ---- single-lane vector setters: scalar input or ARTIST VecFloat input, as declared ----
// ---- effect-state bit setters / togglers ----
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
