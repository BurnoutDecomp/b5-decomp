// GameSource/Jobs/Traffic/UpdateVehiclesJob.cpp -- BrnTraffic::UpdateVehiclesJob.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. The class is absent from the DecFIGS DWARF, so the
// TrafficEntityModule::UpdateVehicles_* family is the structural key and the asm decides every
// divergence. Every member offset comes from the raw assembly listing, never from the pseudocode
// (Hex-Rays renders this class's member reads in two incompatible index forms inside
// MoveToNextVehicle alone).

// ARTIST runs this object's header constants in the order BrnVehicleConstants.h (0x82CD3AC8 / 3AD0: BrnWorldSharedConstants.h
// :83/:84, the vehicle constants), BrnTrafficConstants.h (3AD4..3ADC), BrnTrafficTweakConstants.h (3AE0..3B24), Wheel.h (3B28..),
// the scene-manager, engine and vehicle-physics headers (3B38..3B68), then BrnTrafficVehicle.h (3B6C); the includes below
// reproduce that order (crtcheck 0x82CD3AC8-0x82CD3B6C).
#define CGS_RESOURCE_PTR_SETS_THIS   // ARTIST 0x82C71ACC, see CgsResourcePtr.h
#include "GameShared/Jobs/CgsJobAssert.h"   // first: the headers below assert in the job form
#define CGS_ARTIST_CGSENTITYID_H_FILE "..\\..\\..\\GameShared\\GameClasses\\SceneManager/CgsEntityId.h"   // 0x8208C644
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficConstants.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficTweakConstants.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/Wheel.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficParam.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficRaceCarCache.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicleTypeRuntime.h"
#include "GameSource/Jobs/Traffic/BrnUpdateVehiclesJob.h"
#include "SharedClasses/Traffic/BrnTrafficHull.h"
#include "SharedClasses/Traffic/BrnTrafficSection.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficMathsUtils.h"   // GetLineLineIntersectionParamXZ
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

#include "GameSource/Jobs/Traffic/BrnTrafficSwerveWatch.h"   // [DIAG] the swerve witness
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficConstants.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficStaticParam.h"   // KU_INVALID_HULL
#include "SharedClasses/Traffic/BrnTrafficSharedConstants.h"
#include "SharedClasses/Traffic/BrnTrafficFuzzyLogic.h"   // FuzzyAND
#include "rw/math/vpu/matrix44affine_operation.h"
#include "rw/math/vpu/vector3_operation.h"
#include "rw/math/vpu/vector4_operation.h"
#include "rw/math/fpu/trig.h"   // DegToRad

// The job-side assertion of this unit, as ARTIST expands it (GetHull 0x829177CC..0x82917820): PrintStringed(file, 0, line,
// message) and the MSR[SE] break of CgsJobAssertBuffer.h, twice, then on with the function.
#include "GameShared/Jobs/CgsJobAssertBuffer.h"
#define UPDATEVEHICLESJOB_CPP "D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameSource\\Jobs\\Traffic\\UpdateVehiclesJob.cpp"
#define UPDATEVEHICLESJOB_ASSERT(expression, line, message)                 \
    {                                                                      \
        if (!(expression))                                                 \
        {                                                                  \
            CGS_JOB_ASSERT_LOG(UPDATEVEHICLESJOB_CPP, line, message);      \
            CGS_JOB_ASSERT_BREAK();                                        \
            CGS_JOB_ASSERT_LOG(UPDATEVEHICLESJOB_CPP, line, message);      \
            CGS_JOB_ASSERT_BREAK();                                        \
        }                                                                  \
    }

// [DIAG] the renderer's present counter. BRN_FRAME_DUMP names its BMPs bb_<guPresentCount>.bmp,
// so stamping the traffic track with it makes a logged number and a dumped pixel come from ONE
// frame -- the same discipline CgsIm2d.cpp and CgsImRenderBufferTemplate.cpp already follow.
namespace renderengine { extern u32 guPresentCount; }

namespace BrnTraffic
{
// [DIAG] NOT IN THE X360 BINARY. The one definition of the swerve watch the world module's
// bring-up camera reads under BRN_WORLD_CAMTRAFFIC. DELETE-WHEN-STABLE.
SwerveWatch gSwerveWatch = { 0.0f, 0.0f, 0.0f, -1, -1, 0u, 0u, 0u,
                             // the chain-crash arm (see the header)
                             0.0f, 0.0f, 0.0f, -1, 0, 0u, 0u };

namespace
{
    // The kill switch of the promotion chain: TrafficEntityModule::SendPhysicalRequests @0x8274C510 drains the lists the job
    // fills and clears them each frame.
    const bool KB_T2_ALLOW_PHYSICAL_PROMOTION = true;
}

// ---------------------------------------------------------------------------------------
// Accessors. Each reproduces the console's bounds asserts in asm order; the baked strings
// are quoted verbatim.
// ---------------------------------------------------------------------------------------

// @0x829177A0 (UpdateVehiclesJob.cpp:54/:69)
Hull* UpdateVehiclesJob::GetHull(u32 luHull) const
{
    UPDATEVEHICLESJOB_ASSERT(luHull < mpParams->muNumHulls, 54, "luHull < mpParams->muNumHulls");
    UPDATEVEHICLESJOB_ASSERT(mpParams->mpapHulls, 69, "mpParams->mpapHulls");
    return mpParams->mpapHulls[luHull];
}

// @0x829178A8 (:94/:95). The console spells the element step as 48 * luSection + mpaSections.
const Section* UpdateVehiclesJob::GetSection(const Hull* lpHull, u32 luHull, u32 luSection) const
{
    UPDATEVEHICLESJOB_ASSERT(lpHull, 94, "lpHull");
    UPDATEVEHICLESJOB_ASSERT(luSection < lpHull->muNumSections, 95, "luSection < lpHull->muNumSections");
    return lpHull->mpaSections + luSection;
}

// @0x82917B18 (:195/:196/:201)
const Param* UpdateVehiclesJob::GetCurrentParam() const
{
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle >= mpParams->muBeginVehicle, 195, "muCurrentVehicle >= mpParams->muBeginVehicle");
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle < mpParams->muEndVehicle, 196, "muCurrentVehicle < mpParams->muEndVehicle");
    UPDATEVEHICLESJOB_ASSERT(mpCurrentParam, 201, "mpCurrentParam");
    return mpCurrentParam;
}

// @0x82917C78 (:209). The console returns GetCurrentParam() + 6*luPlan + 8, i.e.
// &maPlans[luPlan] with the 6-byte ParamPlan stride.
const ParamPlan* UpdateVehiclesJob::GetCurrentParamPlan(u32 luPlan) const
{
    UPDATEVEHICLESJOB_ASSERT(luPlan < KU_PARAM_NUM_PLANS, 209, "luPlan < KU_PARAM_NUM_PLANS");
    return GetCurrentParam()->maPlans + luPlan;
}

// @0x82917D18 (:216/:217/:222)
const ParamTransform* UpdateVehiclesJob::GetCurrentParamTransform() const
{
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle >= mpParams->muBeginVehicle, 216, "muCurrentVehicle >= mpParams->muBeginVehicle");
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle < mpParams->muEndVehicle, 217, "muCurrentVehicle < mpParams->muEndVehicle");
    UPDATEVEHICLESJOB_ASSERT(mpCurrentParamTransform, 222, "mpCurrentParamTransform");
    return mpCurrentParamTransform;
}

// @0x82917E78 (:230/:231/:236)
Vehicle* UpdateVehiclesJob::GetCurrentVehicle()
{
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle >= mpParams->muBeginVehicle, 230, "muCurrentVehicle >= mpParams->muBeginVehicle");
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle < mpParams->muEndVehicle, 231, "muCurrentVehicle < mpParams->muEndVehicle");
    UPDATEVEHICLESJOB_ASSERT(mpCurrentVehicle, 236, "mpCurrentVehicle");
    return mpCurrentVehicle;
}

// @0x82917FD8 (:244/:245/:250) -- the const overload, which IDA leaves as sub_82917FD8.
const Vehicle* UpdateVehiclesJob::GetCurrentVehicle() const
{
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle >= mpParams->muBeginVehicle, 244, "muCurrentVehicle >= mpParams->muBeginVehicle");
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle < mpParams->muEndVehicle, 245, "muCurrentVehicle < mpParams->muEndVehicle");
    UPDATEVEHICLESJOB_ASSERT(mpCurrentVehicle, 250, "mpCurrentVehicle");
    return mpCurrentVehicle;
}

// @0x82919488 (:258/:259/:262). Returns by value through an sret buffer.
Matrix44Affine UpdateVehiclesJob::GetCurrentVehicleTransform() const
{
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle >= mpParams->muBeginVehicle, 258, "muCurrentVehicle >= mpParams->muBeginVehicle");
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle < mpParams->muEndVehicle, 259, "muCurrentVehicle < mpParams->muEndVehicle");
    UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(mCurrentVehicleTransform), 262, "IsValid( mCurrentVehicleTransform )");
    return mCurrentVehicleTransform;
}

// @0x829197A8 (:270/:271/:274)
void UpdateVehiclesJob::SetCurrentVehicleTransform(const Matrix44Affine& lTransform)
{
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle >= mpParams->muBeginVehicle, 270, "muCurrentVehicle >= mpParams->muBeginVehicle");
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle < mpParams->muEndVehicle, 271, "muCurrentVehicle < mpParams->muEndVehicle");
    UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lTransform), 274, "IsValid( lTransform )");
    mCurrentVehicleTransform = lTransform;
}

// @0x82918138 (:281/:282/:287)
VehicleAxles* UpdateVehiclesJob::GetCurrentVehicleAxles() const
{
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle >= mpParams->muBeginVehicle, 281, "muCurrentVehicle >= mpParams->muBeginVehicle");
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle < mpParams->muEndVehicle, 282, "muCurrentVehicle < mpParams->muEndVehicle");
    UPDATEVEHICLESJOB_ASSERT(mpCurrentVehicleAxles, 287, "mpCurrentVehicleAxles");
    return mpCurrentVehicleAxles;
}

// @0x82918298 (:295/:296/:297/:302)
const VehicleTypeRuntime* UpdateVehiclesJob::GetCurrentVehicleTypeRuntime() const
{
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle >= mpParams->muBeginVehicle, 295, "muCurrentVehicle >= mpParams->muBeginVehicle");
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle < mpParams->muEndVehicle, 296, "muCurrentVehicle < mpParams->muEndVehicle");
    UPDATEVEHICLESJOB_ASSERT(GetCurrentVehicle()->IsAlive(), 297, "GetCurrentVehicle()->IsAlive()");
    UPDATEVEHICLESJOB_ASSERT(mpCurrentVehicleTypeRuntime, 302, "mpCurrentVehicleTypeRuntime");
    return mpCurrentVehicleTypeRuntime;
}

// @0x829179A8 (368 B). ARTIST asserts lpHull (0x84), lpSection (0x85) and `lpHull->GetSection( luSection ) == lpSection`
// (0x86, the GetSection call at 0x82917A90), then returns Hull::GetRungLengthsForSection(luSection): a second GetSection
// call and `lwz r10,0(r3) ; lwz r11,0x18(r30) ; slwi r10,r10,2 ; add r3,r11,r10` (0x82917AFC..0x82917B0C). The hull
// index argument (r6) is not read.
const f32* UpdateVehiclesJob::GetRungLengthsForSection(const Hull* lpHull,
                                                       const Section* lpSection,
                                                       u32 luHull,
                                                       u32 luSection) const
{
    UPDATEVEHICLESJOB_ASSERT(lpHull, 132, "lpHull");
    UPDATEVEHICLESJOB_ASSERT(lpSection, 133, "lpSection");
    UPDATEVEHICLESJOB_ASSERT(lpHull->GetSection(luSection) == lpSection, 134, "lpHull->GetSection( luSection ) == lpSection");
    return lpHull->GetRungLengthsForSection(luSection);
}

// ---------------------------------------------------------------------------------------
// Setup + iteration
// ---------------------------------------------------------------------------------------

// @0x82919AD0 (:360). Seeds the whole job: params pointer, the pre-decremented cursor, the
// effect random, the four swerve envelope sets and the eight tuning vectors, then clears the
// five per-vehicle caches. Store order below is the asm's.
void UpdateVehiclesJob::Initialise(UpdateVehiclesJobParams* lpParams)
{
    UPDATEVEHICLESJOB_ASSERT(lpParams, 360, "lpParams");

    mpParams = lpParams;

    // 0x82919B58..0x82919B70: the cursor starts one BEFORE muBeginVehicle so the first
    // MoveToNextVehicle lands on it. The console stores it as a halfword, so the wrap at
    // muBeginVehicle == 0 is a u16 wrap.
    muCurrentVehicle = static_cast<u16>(lpParams->muBeginVehicle - 1);

    // 0x82919B78..0x82919B94
    muEffectTickRate = static_cast<u8>(static_cast<s32>(lpParams->mfSimTimeStep * KF_BULB_WARMTH_DELTA_PER_SECOND));

    // 0x82919B9C: the 6x ld/std copy of the 48-byte Random.
    mEffectRand = lpParams->mEffectRand;

    mClosingSpeedEnvelopes.Construct();
    mLanePosEnvelopes.Construct();
    mDistanceEnvelopes.Construct();
    mAngleEnvelopes.Construct();

    // 0x82919BE0..0x82919FEC. SetEnvelope(index, attackStart, attackStop, decayStart,
    // decayStop) -- the four scalars arrive splatted in v1..v4 in that order.
    // 0x82919C48/0x82919CB4/0x82919D20/0x82919D8C -- all four r3 = r29 = this+0xA0 (set 0).
    mClosingSpeedEnvelopes.SetEnvelope(0, -1000.1f /* 0x820C26D4 */, -1000.0f /* 0x8200D4F8 */, -4.0f, -3.0f);
    mClosingSpeedEnvelopes.SetEnvelope(1, -3.5f, -2.0f, -0.5f, 0.5f);
    mClosingSpeedEnvelopes.SetEnvelope(2, 0.0f /* 0x82001CC0 */, 3.0f /* 0x82004270 */, 1000.0f /* 0x82009E10 */, 1000.1f /* 0x820C26D0 */);
    mClosingSpeedEnvelopes.SetEnvelope(3, 10.0f /* 0x82004A20 */, 20.0f /* 0x820054CC */, 75.0f /* 0x82019A30 */, 95.0f /* 0x8200A030 */);

    mLanePosEnvelopes.SetEnvelope(0, -2.5f, -1.5f, 1.5f, 2.5f);
    mLanePosEnvelopes.SetEnvelope(1, -8.5f, -7.0f, 7.0f, 8.5f);
    mLanePosEnvelopes.SetEnvelope(2, -3.5f, -2.0f, 2.0f, 3.5f);

    // 0x82919F24/0x82919F80 -- both r3 = r27 = this+0x120 (set 2). Envelope 0 is the whole
    // swerve gate CalcSwerveAmount tests at 0x8291D16C.
    mDistanceEnvelopes.SetEnvelope(0, -25.0f, -15.0f, 80.0f, 110.0f);
    mDistanceEnvelopes.SetEnvelope(1, -3.0f, 0.0f /* 0x82001CC0 */, 50.0f, 65.0f);

    mAngleEnvelopes
        .SetEnvelope(0, -10.0f, -1.0f, -0.96499997f, -0.90600002f);

    // 0x8291A070..0x8291A1BC -- the eight tuning vectors, built in three stack blocks.
    mTuneLimits = Vector4( rw::math::fpu::MAX_FLOAT, rw::math::fpu::TWO_PI, 4.0f /* 0x82004EF4 */, 0.1f /* 0x82004014 */ );
    mTuneSwerve = Vector4( 1.25f /* 0x820092CC */, 0.5f /* 0x82001DA0 */,
                                     KF_VEHICLE_OPTIMAL_DISTANCE_FROM_TARGET_lhs, KF_VEHICLE_SPEED_BALANCE_FACTOR_lhs );
    mTuneLane = Vector4( KF_VEHICLE_DIRECTION_DAMPING_FACTOR_lhs, KF_VEHICLE_MIN_DISTANCE_TO_MOVE_lhs, KF_APPROX_LANE_WIDTH_lhs, 0.0f /* 0x82001CC0 */ );

    // 0x8291A088/0x8291A09C: two runtime sin() calls. The doubles at 0x82100D60 / 0x8200D500 are 35 and 10 times the float
    // DEGREES_TO_RADIANS, folded without rounding to f32. Lane z scales a half length by a fifth (MoveToTarget 0x8291C7E4..0x8291C920):
    // the pooled 0.2 at 0x82004744 is a folded quotient, for a plain 0.2f takes the named constant of mTuneFilters below.
    mTuneAngles = Vector4( rw::math::fpu::Sin(rw::math::fpu::DegToRad(10.0f)),
                                     rw::math::fpu::Sin(rw::math::fpu::DegToRad(35.0f)),
                                     1.0f / 5.0f, KF_VEHICLE_MAX_STEERING_DELTA_lhs );

    mTuneLaneCentre = Vector4( KF_MAX_DIST_ACROSS_LANE_lhs, KF_VEHICLE_STOPLINE_SIDE_SPACE_lhs,
                                     KF_VEHICLE_STOPLINE_SIDE_VARIATION_lhs,
                                     KF_VEHICLE_MAX_DIST_FROM_LANE_CENTRE_lhs );

    // Lane z is rebuilt from the params every Initialise: mfSimTimeStep^2 * 360.
    mTuneFilters = Vector4( KF_VEHICLE_RECIP_ROLL_SPEED_MIN_lhs, KF_VEHICLE_ROLL_FACTOR_lhs,
                                     mpParams->mfSimTimeStep * mpParams->mfSimTimeStep
                                     * KF_VEHICLE_ROLL_FILTER_lhs,
                                     KF_VEHICLE_PITCH_RECIP_MAX_DECEL_lhs /* 0x82100860 */ );

    mTuneTime = Vector4( KF_VEHICLE_PITCH_DAMPING_FACTOR_lhs, KF_VEHICLE_PITCH_SCALE_lhs,
                                     mpParams->mfSimTimeStep,
                                     mpParams->mfSimTimeSinceLastDecision );

    mTuneMove = Vector4( 0.15f /* 0x82004E58 */, 0.0f /* 0x82001CC0 */,
                                     0.125f /* 0x82004010 */, 15.0f /* 0x820047C4 */ );

    // 0x8291A198..0x8291A1B0
    mpCurrentVehicle            = 0;
    mpCurrentVehicleAxles       = 0;
    mpCurrentVehicleTypeRuntime = 0;
    mpCurrentParam              = 0;
    mpCurrentParamTransform     = 0;
}

// @0x8291A1D0 (:493..:503). Advance the cursor and re-seat the five per-vehicle caches plus
// the copied-in transform. Returns false once the cursor reaches muEndVehicle.
bool UpdateVehiclesJob::MoveToNextVehicle()
{
    UPDATEVEHICLESJOB_ASSERT(mpParams->mpaVehicles, 493, "mpParams->mpaVehicles");
    UPDATEVEHICLESJOB_ASSERT(mpParams->mpaVehicleTransforms, 494, "mpParams->mpaVehicleTransforms");
    UPDATEVEHICLESJOB_ASSERT(mpParams->mpaVehicleAxles, 495, "mpParams->mpaVehicleAxles");
    UPDATEVEHICLESJOB_ASSERT(mpParams->mpaVehicleRuntimeData, 496, "mpParams->mpaVehicleRuntimeData");
    UPDATEVEHICLESJOB_ASSERT(mpParams->mpaParams, 497, "mpParams->mpaParams");
    UPDATEVEHICLESJOB_ASSERT(mpParams->mpaParamTransforms, 498, "mpParams->mpaParamTransforms");

    muCurrentVehicle = static_cast<u16>(muCurrentVehicle + 1);
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle >= mpParams->muBeginVehicle, 503, "muCurrentVehicle >= mpParams->muBeginVehicle");

    if (muCurrentVehicle < mpParams->muEndVehicle)
    {
        // The pool arrays are indexed by the vehicle's own index, not the slice's.
        mpCurrentVehicle = mpParams->mpaVehicles + muCurrentVehicle;
        if (mpCurrentVehicle->IsAlive())
        {
            mCurrentVehicleTransform    = mpParams->mpaVehicleTransforms[muCurrentVehicle];
            mpCurrentVehicleAxles       = mpParams->mpaVehicleAxles + muCurrentVehicle;
            const u32 luVehicleType     = mpCurrentVehicle->GetVehicleType();
            mpCurrentVehicleTypeRuntime = mpParams->mpaVehicleRuntimeData + luVehicleType;
            mpCurrentParam              = mpParams->mpaParams + muCurrentVehicle;
            mpCurrentParamTransform     = mpParams->mpaParamTransforms + muCurrentVehicle;
        }
        else
        {
            // 0x8291A5B4: a dead slot still advances the cursor; only the derived caches are cleared.
            mpCurrentVehicleAxles       = 0;
            mpCurrentVehicleTypeRuntime = 0;
            mpCurrentParam              = 0;
            mpCurrentParamTransform     = 0;
        }
        return true;
    }
    return false;
}

// @0x82918468 (:590..:612). Publish the working transform back into the shared pool.
void UpdateVehiclesJob::WriteBackCurrentVehicle()
{
    UPDATEVEHICLESJOB_ASSERT(mpParams->mpaVehicles, 590, "mpParams->mpaVehicles");
    UPDATEVEHICLESJOB_ASSERT(mpParams->mpaVehicleTransforms, 591, "mpParams->mpaVehicleTransforms");
    UPDATEVEHICLESJOB_ASSERT(mpParams->mpaVehicleAxles, 592, "mpParams->mpaVehicleAxles");
    UPDATEVEHICLESJOB_ASSERT(mpParams->mpaVehicleRuntimeData, 593, "mpParams->mpaVehicleRuntimeData");
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle >= mpParams->muBeginVehicle, 611, "muCurrentVehicle >= mpParams->muBeginVehicle");
    UPDATEVEHICLESJOB_ASSERT(muCurrentVehicle < mpParams->muEndVehicle, 612, "muCurrentVehicle < mpParams->muEndVehicle");

    mpParams->mpaVehicleTransforms[muCurrentVehicle] = mCurrentVehicleTransform;
}

// @0x8291DCC8. The whole job: Initialise, then walk the slice.
void UpdateVehiclesJob::Execute(UpdateVehiclesJobParams* lpParams, void* /*lpWorkspace*/)
{
    Initialise(lpParams);

    while (MoveToNextVehicle())
    {
        const Vehicle* lpVehicle = GetCurrentVehicle();
        if (lpVehicle->IsAlive() && lpVehicle->HasEntity())
        {
            UpdateVehicle();
            WriteBackCurrentVehicle();
        }
    }

    mpParams = 0;
}

// ---------------------------------------------------------------------------------------
// Per-vehicle driving
// ---------------------------------------------------------------------------------------

// @0x8291D810 (:633/:634). One vehicle's step: the race car it reacts to, the swerve, the target position, the move, the effects
// and the requests to become a physical vehicle.
void UpdateVehiclesJob::UpdateVehicle()
{
    Vehicle* lpVehicle = GetCurrentVehicle();
    UPDATEVEHICLESJOB_ASSERT(lpVehicle->IsAlive(), 633, "lpVehicle->IsAlive()");
    UPDATEVEHICLESJOB_ASSERT(lpVehicle->HasEntity(), 634, "lpVehicle->HasEntity()");

    const Param* lpParam = GetCurrentParam();

    if (!lpVehicle->IsPhysical())
    {
        lpVehicle->SetSpeed(lpParam->mfSpeed);
        lpVehicle->SetBrakelightsOn((lpParam->mxEffectAndHistoryState & 0x01u) != 0);   // 0x8291D938: the bit has no name in DWARF's enum
    }

    Vector3  lRaceCarPosition = rw::math::vpu::GetVector3_Zero();
    Vector3  lRaceCarVelocity = rw::math::vpu::GetVector3_Zero();
    Vector3  lRaceCarDirection = rw::math::vpu::GetVector3_ZAxis();
    VecFloat lfRaceCarSpeed = rw::math::vpu::GetVecFloat_Zero();
    VecFloat lfRaceCarDistSq = rw::math::vpu::GetVecFloat_Zero();
    const bool lbFoundRaceCar = FindInterestingRaceCar(lRaceCarPosition, lRaceCarVelocity, lRaceCarDirection,
                                                       lfRaceCarSpeed, lfRaceCarDistSq);

    bool lbPartialUpdate;
    const f32 lfBehaviourCentreDistSq =
        rw::math::vpu::MagnitudeSquared(Vector3(mpParams->mBehaviourCentre) - GetCurrentVehicleTransform().Pos());
    if (lfBehaviourCentreDistSq < KF_VEHICLE_PARTIAL_UPDATE_DISTANCE_SQ)
    {
        lbPartialUpdate = false;
        lpVehicle->SetWasPartiallyUpdated(false);
    }
    else
    {
        lbPartialUpdate = true;
        lpVehicle->SetWasPartiallyUpdated(true);
    }

    f32  lfSwerveAmount = 0.0f;
    bool lbIsExtreme = false;
    bool lbIsNormalPhysical = false;
    bool lbIsSwerving = false;

    if (!lpVehicle->IsSympatheticallyCrashing())
    {
        if (!lbPartialUpdate && mpParams->mbGameModeAllowsSwerving && lbFoundRaceCar)
        {
            lfSwerveAmount = CalcSwerveAmount(lRaceCarPosition, lRaceCarVelocity, lRaceCarDirection, lfRaceCarSpeed,
                                              &lbIsExtreme, &lbIsNormalPhysical);
            UpdateSwerveState(lRaceCarPosition, &lfSwerveAmount, &lbIsExtreme);
        }
        lbIsSwerving = lbIsExtreme || lbIsNormalPhysical;

        Vector3 lTargetPos;
        CalcTargetPos(lfSwerveAmount, lTargetPos, lbIsSwerving);
        lpVehicle->SetTargetPos(lTargetPos);

        if (!lpVehicle->IsPhysical())
        {
            MoveToTarget(lTargetPos, lbPartialUpdate);

            if (!mpParams->mbDEBUGStopTrafficMoving)
            {
                // The target of both requests is the local player's car (entity type 1).
                if (lbIsExtreme && mpParams->miLocalPlayerIndex != -1)
                {
                    CgsSceneManager::EntityId lTargetEntityId;
                    lTargetEntityId.Set(1, mpParams->miLocalPlayerIndex, 0);
                    RequestNewPhysicalVehicle(muCurrentVehicle, E_PHYSICALREASON_SWERVING, lTargetEntityId);
                }
                else if (lbIsNormalPhysical)
                {
                    CgsSceneManager::EntityId lTargetEntityId;
                    lTargetEntityId.Set(1, mpParams->miLocalPlayerIndex, 0);
                    RequestNewPhysicalVehicle(muCurrentVehicle, E_PHYSICALREASON_NORMAL, lTargetEntityId);
                }
            }
        }
    }

    if (!lbPartialUpdate)
    {
        UpdateEffects(lpParam);
    }

    if (lpParam->IsAlive() && lpParam->miBehaviour == 0 && !lpVehicle->IsPhysical()
        && !lpVehicle->IsSympatheticallyCrashing())
    {
        RequestNewPhysicalVehicle(muCurrentVehicle, E_PHYSICALREASON_SYMPATHETIC_CRASHING, lpParam->mSympCrashTarget);
    }
}

// @0x8291B258 (:796). Walk the cached race-car list and keep the nearest one: every entry is read and the winner is
// selected register by register.
bool UpdateVehiclesJob::FindInterestingRaceCar(Vector3& lrOutPosition,
                                               Vector3& lrOutLinearVelocity,
                                               Vector3& lrOutDirection,
                                               VecFloat& lrOutSpeed,
                                               VecFloat& lrOutDistanceSq) const
{
    const Vector3 lVehiclePos = GetCurrentVehicleTransform().Pos();

    Vector3  lPosition       = rw::math::vpu::GetVector3_Zero();
    Vector3  lLinearVelocity = rw::math::vpu::GetVector3_Zero();
    Vector3  lDirection      = rw::math::vpu::GetVector3_ZAxis();
    VecFloat lfSpeed         = rw::math::vpu::GetVecFloat_Zero();
    VecFloat lfMinDistSq     = VecFloat(mTuneLimits[0]);

    if (GetRaceCarState()->mRaceCarPositions.GetLength() != 0)
    {
        bool lbFoundRaceCar = false;

        for (u32 luRaceCar = 0; luRaceCar < GetRaceCarState()->mRaceCarPositions.GetLength(); ++luRaceCar)
        {
            const Vector3 lRaceCarPos = GetRaceCarState()->mRaceCarPositions[luRaceCar];
            const VecFloat lfDistSq = rw::math::vpu::MagnitudeSquared(lRaceCarPos - lVehiclePos);
            const rw::math::vpu::MaskScalar lbNearer = rw::math::vpu::CompLessThan(lfDistSq, lfMinDistSq);

            lbFoundRaceCar  = lbFoundRaceCar || lbNearer.GetBool();
            lPosition       = rw::math::vpu::Select(lbNearer, lRaceCarPos, lPosition);

            const Vector3 lRaceCarVelocity = GetRaceCarState()->mRaceCarLinearVelocities[luRaceCar];
            lLinearVelocity = rw::math::vpu::Select(lbNearer, lRaceCarVelocity, lLinearVelocity);

            const Vector3 lRaceCarDirection = GetRaceCarState()->mRaceCarXZVelocityDirs[luRaceCar];
            lDirection      = rw::math::vpu::Select(lbNearer, lRaceCarDirection, lDirection);

            lfSpeed         = rw::math::vpu::Select(lbNearer, GetRaceCarState()->mRaceCarSpeeds[luRaceCar], lfSpeed);
            lfMinDistSq     = rw::math::vpu::Select(lbNearer, lfDistSq, lfMinDistSq);
        }

        UPDATEVEHICLESJOB_ASSERT(lbFoundRaceCar, 796, "lbFoundRaceCar");

        lrOutPosition       = lPosition;
        lrOutLinearVelocity = lLinearVelocity;
        lrOutDirection      = lDirection;
        lrOutSpeed          = lfSpeed;
        lrOutDistanceSq     = lfMinDistSq;
        return true;
    }

    lrOutDistanceSq = VecFloat(mTuneLimits[0]);
    return false;
}

// @0x8291A5E0 (:1283/:1284). TrafficEntityModule::UpdateVehicles_CalcTargetPos's counterpart; the lane-centring weight
// comes from the vehicle's speed (mTuneMove.z, 1/8), a left neighbour biases the line to the negative side, a right one to
// the positive side (0x8291A7DC / 0x8291A800). A swerving vehicle takes its offset as it is.
void UpdateVehiclesJob::CalcTargetPos(VecFloat lfSwerve, Vector3& lrOutTargetPos,
                                      bool lbIsSwerving) const
{
    UPDATEVEHICLESJOB_ASSERT(GetCurrentVehicle()->IsAlive(), 1283, "GetCurrentVehicle()->IsAlive()");
    UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lfSwerve), 1284, "RwMath::IsValid( lfSwerve )");

    const Param* lpParam = GetCurrentParam();
    const ParamTransform* lpParamTransform = GetCurrentParamTransform();
    const Vehicle* lpVehicle = GetCurrentVehicle();

    VecFloat lfRandomVal;
    lfRandomVal = lpVehicle->GetRandomVal();
    VecFloat lfSpeed;
    lfSpeed = lpVehicle->GetSpeed();
    VecFloat lfDistAcrossLane = lpVehicle->GetDistAcrossLane() + lfSwerve * VecFloat(mTuneLane[2]);

    VecFloat lfDistAcross;
    if (!lbIsSwerving)
    {
        lfDistAcrossLane = rw::math::vpu::Clamp(lfDistAcrossLane, -VecFloat(mTuneLaneCentre[0]), VecFloat(mTuneLaneCentre[0]));

        // 0x8291A798 / 0x8291A7E8: KU_UNKNOWN_NEIGHBOUR and the 0xFFFF "none" above it both count as no neighbour.
        VecFloat lfCentreLine = rw::math::vpu::GetVecFloat_Zero();
        if (lpParam->mauNeighbourData[E_LEFT] < KU_UNKNOWN_NEIGHBOUR)
        {
            lfCentreLine = -VecFloat(mTuneLaneCentre[1]);
        }
        else if (lpParam->mauNeighbourData[E_RIGHT] < KU_UNKNOWN_NEIGHBOUR)
        {
            lfCentreLine = VecFloat(mTuneLaneCentre[1]);
        }
        lfCentreLine += lfRandomVal * VecFloat(mTuneLaneCentre[2]) * rw::math::vpu::GetVecFloat_Two() - VecFloat(mTuneLaneCentre[2]);

        const VecFloat lfSpeedScale = rw::math::vpu::Clamp(lfSpeed * VecFloat(mTuneMove[2]),
                                                           rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One());
        lfDistAcross = lfCentreLine + (lfDistAcrossLane - lfCentreLine) * (lfSpeedScale * lfSpeedScale);
        lfDistAcross = rw::math::vpu::Clamp(lfDistAcross, -VecFloat(mTuneLaneCentre[3]), VecFloat(mTuneLaneCentre[3]));
    }
    else
    {
        lfDistAcross = lfDistAcrossLane;
    }

    lrOutTargetPos = lpParamTransform->GetLerpedPositionAcross(lfDistAcross);
}

// Kinematic mover: walk the front axle toward the target, shape the speed, filter steering / roll / pitch, spin the wheels, seat both
// axles, republish the matrix. TrafficEntityModule::UpdateVehicles_MoveToTarget's counterpart: no early exit (one epilogue, 0x8291CE34),
// a distance clamp in place of the small-error return, the pitch only clamped, PlaceVehicleOnRoad 0x82918A20 for the road collision and
// every KF_ constant a lane of the vectors Initialise 0x82919AD0 fills.
// @0x8291BEE0 (:1341). lTargetPos arrives in v1, lbPartialUpdate in r4.
void UpdateVehiclesJob::MoveToTarget(Vector3 lTargetPos, bool lbPartialUpdate)
{
    Vehicle* lpVehicle = GetCurrentVehicle();
    VehicleAxles* lpVehicleAxles = GetCurrentVehicleAxles();
    Matrix44Affine lVehicleTransform = GetCurrentVehicleTransform();
    UPDATEVEHICLESJOB_ASSERT(lpVehicle->IsAlive(), 1341, "lpVehicle->IsAlive()");
    UPDATEVEHICLESJOB_ASSERT(lpVehicleAxles, 1342, "lpVehicleAxles");
    const Vector3 lOldUp = lVehicleTransform.Up();
    const Vector3 lOldAt = lVehicleTransform.At();
    const Vector3 lOldPos = lVehicleTransform.Pos();
    UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lVehicleTransform), 1343, "RwMath::IsValid( lVehicleTransform )");

    const VehicleTypeRuntime* lpVehicleTypeRuntime = GetCurrentVehicleTypeRuntime();
    UPDATEVEHICLESJOB_ASSERT(lpVehicleTypeRuntime, 1346, "lpVehicleTypeRuntime");

    const VecFloat lfBackAxleOffset = lpVehicleTypeRuntime->GetBackAxleOffset();
    const Vector3 lOldFrontAxlePos = lpVehicleAxles->mFrontAxle.mPosAndWheelRadius.GetVector3();
    UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lOldFrontAxlePos), 1350, "RwMath::IsValid( lOldFrontAxlePos )");

    const Vector3 lMoveVector = lTargetPos - lOldFrontAxlePos;
    UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lMoveVector), 1353, "RwMath::IsValid( lMoveVector )");
    const VecFloat lfMaxDistanceToMove = rw::math::vpu::Magnitude(lMoveVector);

    Vector4 lPitch_Roll_Steering_WheelRot = lpVehicle->GetPitch_Roll_Steering_WheelRot();
    const Param* lpParam = GetCurrentParam();
    const ParamTransform* lpParamTransform = GetCurrentParamTransform();
    const Vector3 lParamDir = lpParamTransform->GetDirection();

    // 0x8291C48C: the pitch limit is 0.1 over the param's front distance.
    const VecFloat lfMaxPitch = 0.1f / lpParam->mfFrontDist;

    // 0x8291C464..0x8291C524: the distance error drives the speed through x + x^3.
    const VecFloat lfSpeedModifier = rw::math::vpu::Dot(lMoveVector, lOldAt) - VecFloat(mTuneSwerve[2]);
    const VecFloat lfSpeedBalance = VecFloat(mTuneSwerve[3]);
    VecFloat lfNewSpeed = lpVehicle->GetSpeed();
    lfNewSpeed += (lfSpeedModifier + lfSpeedModifier * lfSpeedModifier * lfSpeedModifier) * lfSpeedBalance * VecFloat(mTuneTime[2]);

    // 0x8291C528..0x8291C5A8: a vehicle and a param both below 0.15 m/s hold the vehicle still.
    const rw::math::vpu::MaskScalar lbVehicleStopped = rw::math::vpu::CompLessThan(lfNewSpeed, VecFloat(mTuneMove[0]));
    const rw::math::vpu::MaskScalar lbStopped =
        rw::math::vpu::And(lbVehicleStopped, rw::math::vpu::CompLessThan(lpParamTransform->GetSpeed(), VecFloat(mTuneMove[0])));
    VecFloat lfDistanceToMove = rw::math::vpu::Clamp(lfNewSpeed * VecFloat(mTuneTime[2]),
                                                     rw::math::vpu::GetVecFloat_Zero(),
                                                     rw::math::vpu::Select(lbStopped, rw::math::vpu::GetVecFloat_Zero(), lfMaxDistanceToMove));
    if (mpParams->mbDEBUGStopTrafficMoving)
    {
        lfDistanceToMove = rw::math::vpu::GetVecFloat_Zero();
    }

    Vector3 lAt = lOldAt;
    const Vector3 lAmortizedParamDir = lParamDir * (lfDistanceToMove * lfNewSpeed * VecFloat(mTuneLane[0])
                                                    * rw::math::vpu::Abs(rw::math::vpu::Dot(lParamDir, lOldAt)));
    UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lMoveVector), 1402, "RwMath::IsValid( lMoveVector )");
    UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lAmortizedParamDir), 1403, "RwMath::IsValid( lAmortizedParamDir )");

    const Vector3 lNewVelocity = lMoveVector + lAmortizedParamDir;
    Vector3 lNewDirection = rw::math::vpu::Select(
        rw::math::vpu::CompNotEqual(rw::math::vpu::MagnitudeSquared(lNewVelocity), rw::math::vpu::GetVecFloat_Zero()),
        rw::math::vpu::Normalize(lNewVelocity), lParamDir);

    // 0x8291C7E4..0x8291C920: the sine of the angle to the new direction, its change limited to mTuneAngles.w a step and
    // itself to a limit that grows with the vehicle's half length.
    const Vector3 lCross = rw::math::vpu::Cross(lNewDirection, lAt);
    VecFloat lfSinTheta = rw::math::vpu::Magnitude(lCross) * rw::math::vpu::Sgn(lCross.GetY());
    const VecFloat lfOldSteering = lPitch_Roll_Steering_WheelRot.GetZ();
    const VecFloat lfSteeringDelta = rw::math::vpu::Clamp(lfSinTheta - lfOldSteering, -VecFloat(mTuneAngles[3]), VecFloat(mTuneAngles[3]));
    const VecFloat lfLength = GetCurrentVehicleTypeRuntime()->GetBBoxHalfSize().GetZ() * VecFloat(mTuneAngles[2]);
    const VecFloat lfMaxSinTheta = rw::math::vpu::Lerp(VecFloat(mTuneAngles[0]), VecFloat(mTuneAngles[1]), lfLength);
    lfSinTheta = rw::math::vpu::Clamp(lfOldSteering + lfSteeringDelta, -lfMaxSinTheta, lfMaxSinTheta);
    lPitch_Roll_Steering_WheelRot.SetZ(lfSinTheta);

    // 0x8291C930..0x8291C9CC: the heading turned by that angle in the XZ plane.
    const VecFloat lfCosTheta = rw::math::vpu::SqrtFast(rw::math::vpu::GetVecFloat_One() - lfSinTheta * lfSinTheta);
    lNewDirection.SetX(lAt.GetX() * lfCosTheta - lAt.GetZ() * lfSinTheta);
    lNewDirection.SetZ(lAt.GetX() * lfSinTheta + lAt.GetZ() * lfCosTheta);

    // 0x8291C988..0x8291C9F0: the roll follows the steering and the speed, filtered over the step.
    const VecFloat lfOldRoll = lPitch_Roll_Steering_WheelRot.GetY();
    VecFloat lfDesiredRoll = rw::math::vpu::Clamp(lfSinTheta * rw::math::vpu::GetVecFloat_Two(),
                                                  rw::math::vpu::GetVecFloat_NegativeOne(), rw::math::vpu::GetVecFloat_One());
    lfDesiredRoll = rw::math::vpu::Clamp(lfDesiredRoll * (lfNewSpeed * VecFloat(mTuneFilters[0])),
                                         rw::math::vpu::GetVecFloat_NegativeOne(), rw::math::vpu::GetVecFloat_One());
    lfDesiredRoll = lfDesiredRoll * VecFloat(mTuneFilters[1]);
    lPitch_Roll_Steering_WheelRot.SetY(lfOldRoll + (lfDesiredRoll - lfOldRoll) * VecFloat(mTuneFilters[2]));

    lPitch_Roll_Steering_WheelRot.SetX(rw::math::vpu::Clamp(VecFloat(lPitch_Roll_Steering_WheelRot.GetX()), -lfMaxPitch, lfMaxPitch));

    UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lNewDirection), 1452, "RwMath::IsValid( lNewDirection )");
    UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lfDistanceToMove), 1453, "RwMath::IsValid( lfDistanceToMove )");

    // 0x8291CB50..0x8291CBB0: a stopped vehicle keeps both axles.
    const Vector3 lBackAxlePos = rw::math::vpu::Select(lbStopped, lpVehicleAxles->mBackAxle.mPosAndWheelRadius.GetVector3(),
                                                       lOldPos + lOldAt * lfBackAxleOffset);
    const Vector3 lFrontAxlePos = rw::math::vpu::Select(lbStopped, lpVehicleAxles->mFrontAxle.mPosAndWheelRadius.GetVector3(),
                                                        lpVehicleAxles->mFrontAxle.mPosAndWheelRadius.GetVector3() + lNewDirection * lfDistanceToMove);
    lpVehicleAxles->mFrontAxle.mPosAndWheelRadius.SetVector3(lFrontAxlePos);
    lpVehicleAxles->mBackAxle.mPosAndWheelRadius.SetVector3(lBackAxlePos);
    lpVehicleAxles->mFrontAxle.mUpAndDebug.SetPlus(rw::math::vpu::GetVecFloat_Zero());
    lpVehicleAxles->mBackAxle.mUpAndDebug.SetPlus(rw::math::vpu::GetVecFloat_Zero());

    if (!lbPartialUpdate)
    {
        PlaceVehicleOnRoad();
    }

    CGS_ASSERT_STREAM_AT(lpVehicleAxles->mFrontAxle.mPosAndWheelRadius.GetPlus() > 0.1f,
                         "Stupidly small wheels on traffic vehicle: " << lpVehicleAxles->mFrontAxle.mPosAndWheelRadius.GetPlus().GetFloat(),
                         UPDATEVEHICLESJOB_CPP, 1483);
    CGS_ASSERT_STREAM_AT(lpVehicleAxles->mFrontAxle.mPosAndWheelRadius.GetPlus() < 2.0f,
                         "Stupidly large wheels on traffic vehicle: " << lpVehicleAxles->mFrontAxle.mPosAndWheelRadius.GetPlus().GetFloat(),
                         UPDATEVEHICLESJOB_CPP, 1484);

    // 0x8291CDF8..0x8291CE0C: the wheels turn by distance over radius, wrapped once at TWO_PI.
    VecFloat lfWheelRot = lPitch_Roll_Steering_WheelRot.GetW()
                          + lfDistanceToMove * rw::math::vpu::ReciprocalFast(lpVehicleAxles->mFrontAxle.mPosAndWheelRadius.GetPlus());
    lfWheelRot = rw::math::vpu::Select(rw::math::vpu::CompGreaterThan(lfWheelRot, VecFloat(mTuneLimits[1])),
                                       lfWheelRot - VecFloat(mTuneLimits[1]), lfWheelRot);
    lPitch_Roll_Steering_WheelRot.SetW(lfWheelRot);

    lpVehicle->UpdateMatrix(lpVehicleAxles, lVehicleTransform, lpVehicleTypeRuntime, lOldUp);
    SetCurrentVehicleTransform(lVehicleTransform);
    lpVehicle->SetPitch_Roll_Steering_WheelRot(lPitch_Roll_Steering_WheelRot);
}

// @0x82918A20 (:1517). Drop both axles onto the lane the param remembers driving over, walking
// the history ring until one intersects. When the back axle finds no rung it inherits the
// front axle's up vector (the vrlimi at 0x82918B84 keeps the back axle's own w).
void UpdateVehiclesJob::PlaceVehicleOnRoad()
{
    VehicleAxles* lpAxles = GetCurrentVehicleAxles();
    const Param* lpParam = GetCurrentParam();
    UPDATEVEHICLESJOB_ASSERT(lpParam, 1517, "lpParam");

    const u32 KU_HISTORY_ENTRIES_TO_TRY = 5;   // `cmplwi cr6, r30, 5` @0x82918B00

    u32 luSegment;
    u32 luHull;

    // 0x82918AAC..0x82918B0C: the front axle's lane, newest history entry first; no hit leaves the vehicle alone.
    for (u32 luHistory = 0; luHistory < KU_HISTORY_ENTRIES_TO_TRY; ++luHistory)
    {
        lpParam->GetHistoryEntry(luHistory, &luSegment, &luHull);
        const LaneRung* lpRung = GetHull(luHull)->mpaRungs + luSegment;
        if (lpAxles->mFrontAxle.TryIntersectWithLane(lpRung[0], lpRung[1]))
        {
            // 0x82918B10..0x82918B70: the back axle, from that entry on.
            while (luHistory < KU_HISTORY_ENTRIES_TO_TRY)
            {
                lpRung = GetHull(luHull)->mpaRungs + luSegment;
                if (lpAxles->mBackAxle.TryIntersectWithLane(lpRung[0], lpRung[1]))
                {
                    return;
                }
                ++luHistory;
                lpParam->GetHistoryEntry(luHistory, &luSegment, &luHull);
            }

            lpAxles->mBackAxle.SetUp(lpAxles->mFrontAxle.GetUp());
            return;
        }
    }
}

// @0x8291CE48 (:1668). LIVE: TrafficEntityModule::SendPhysicalRequests
// @0x8274C510 drains mpOutNewPhysicalRequests every PrePhysicsUpdate.
void UpdateVehiclesJob::RequestNewPhysicalVehicle(u16 luVehicle, PhysicalReason leReason,
                                                  CgsSceneManager::EntityId lTargetEntityId)
{
    if (!KB_T2_ALLOW_PHYSICAL_PROMOTION)
    {
        // Kill switch only (KB_T2_ALLOW_PHYSICAL_PROMOTION above). Flip it to false to take
        // the whole world-side promotion chain out of the frame without unmounting anything.
        return;
    }

    UPDATEVEHICLESJOB_ASSERT(mpParams->mpOutNewPhysicalRequests, 1668, "mpParams->mpOutNewPhysicalRequests");

    if (mpParams->mpOutNewPhysicalRequests->GetLength() != 25)
    {
        PhysicalRequestInfo lInfo;
        lInfo.Construct(luVehicle, leReason, lTargetEntityId);
        mpParams->mpOutNewPhysicalRequests->Append(lInfo);
    }
}

// @0x8291A8C0. The headlights, horn and indicators of the current vehicle, then its own per-frame effects.
void UpdateVehiclesJob::UpdateEffects(const Param* lpParam)
{
    const f32 lfRandomVal = lpParam->mfRandomVal;
    bool lbIsAnnoyed  = false;
    bool lbIsCrashing = false;

    Vehicle* lpVehicle = GetCurrentVehicle();
    if (lpVehicle->IsSympatheticallyCrashing() || lpVehicle->IsRecoveringFromSlam())
    {
        lbIsCrashing = true;
    }

    if (rw::math::vpu::Abs(lpVehicle->GetSwerveAmount()) > KF_PARAM_MIN_SWERVE_FOR_ANNOYANCE
        && KF_VEHICLE_MIN_REACT_TO_PLAYER_SPEED <= lpVehicle->GetSpeed()   // 0x82100844
        && lpParam->miBehaviour != Param::KI_BEHAVIOUR_FOLLOWING_RACE_CAR
        && (lpParam->miBehaviour != Param::KI_BEHAVIOUR_STOPPING_FOR_OBSTRUCTION || lfRandomVal < KF_PARAM_IMPATIENCE_PROB)
        && !lbIsCrashing)
    {
        lbIsAnnoyed = true;
    }

    if (lbIsAnnoyed
        && rw::math::vpu::Abs(lpVehicle->GetSwerveAmount()) < 0.9f   // 0x8210084C
        && lfRandomVal <= KF_PARAM_FLASH_LIGHTS_PROB)
    {
        lpVehicle->SetFlashingHeadlights(true, &mEffectRand);
    }
    else
    {
        lpVehicle->SetFlashingHeadlights(false, &mEffectRand);
    }

    // 0x82100DDC is 1.0f - 0.8f.
    if ((lbIsAnnoyed && lfRandomVal >= 1.0f - KF_PARAM_BEEP_HORN_PROB)
        || (lbIsCrashing && lfRandomVal < KF_PARAM_BEEP_HORN_PROB_PANICKING))
    {
        lpVehicle->SetHornOn(true);
    }
    else
    {
        lpVehicle->SetHornOn(false);
    }

    if (lpParam->ShouldBeIndicatingLeft() && !lbIsCrashing)
    {
        UPDATEVEHICLESJOB_ASSERT(!lpParam->ShouldBeIndicatingRight(), 1625, "!lpParam->ShouldBeIndicatingRight()");
        lpVehicle->SetIndicatingRight(false);
        lpVehicle->SetIndicatingLeft(true);
    }
    else if (lpParam->ShouldBeIndicatingRight() && !lbIsCrashing)
    {
        lpVehicle->SetIndicatingLeft(false);
        lpVehicle->SetIndicatingRight(true);
    }
    else
    {
        lpVehicle->SetIndicatingLeft(false);
        lpVehicle->SetIndicatingRight(false);
    }

    lpVehicle->UpdateEffects(mpParams->mfSimTimeStep, static_cast<s8>(muEffectTickRate), &mEffectRand);
}

// @0x8291B508 (:996). ARTIST takes the SECTION-LOCAL rung slice through GetRungLengthsForSection, reads the lane position
// from ParamTransform::GetLerpedPos, and spells CalcDistanceFromEndOfSection inline as
// Section::mfLength - CalcDistanceAlongSection.
f32 UpdateVehiclesJob::GetObjectEstimatedDistanceToLaneCenterAccordingToParam(
    Vector3 lObjectPos, Vector3& lrOutPredictedPos) const
{
    const Matrix44Affine lVehicleTransform = GetCurrentVehicleTransform();
    const Param* lpParam = GetCurrentParam();
    u32 luHull = lpParam->muHullIndex;         // ARTIST r29 (0x8291B550)
    const Hull* lpHull = GetHull(lpParam->muHullIndex);
    u32 luSection = lpParam->muSectionIndex;   // ARTIST r27 (0x8291B558)
    const Section* lpSection = GetSection(lpHull, luHull, luSection);

    // Signed by Dot(diff, At) so a race car behind the vehicle reads negative (vcmpgtfp / vsel, 0x8291B634).
    const Vector3 lDiffPosition = lObjectPos - GetCurrentParamTransform()->GetLerpedPos();
    const f32 lfMagnitude = rw::math::vpu::Magnitude(lDiffPosition);
    f32 lfDistanceToObject = rw::math::vpu::Select(
        rw::math::vpu::CompGreaterThan(rw::math::vpu::Dot(lDiffPosition, lVehicleTransform.At()), rw::math::vpu::GetVecFloat_Zero()),
        lfMagnitude, -lfMagnitude);

    f32 lfParamAlong   = lpParam->mfParamAlong;
    u32 luSegmentAlong = lpParam->muCurrentSegment;

    f32 lfDistanceToEndOfSection =
        lpSection->CalcDistanceFromEndOfSection(lfParamAlong, luSegmentAlong,
                                                GetRungLengthsForSection(lpHull, lpSection, luHull, luSection));

    if (lfDistanceToObject > 0.0f && lfDistanceToObject > lfDistanceToEndOfSection)
    {
        for (u32 luPlan = 0; luPlan < KU_PARAM_NUM_PLANS; ++luPlan)
        {
            const ParamPlan* lpPlan = GetCurrentParamPlan(luPlan);
            UPDATEVEHICLESJOB_ASSERT(lpPlan, 996, "lpPlan");

            if (lpPlan->muType == ParamPlan::E_TYPE_CHANGE_SECTION
                && lpPlan->mChangeSectionData.muNewHull != KU_INVALID_HULL)
            {
                luHull    = lpPlan->mChangeSectionData.muNewHull;
                lpHull    = GetHull(luHull);
                luSection = lpPlan->mChangeSectionData.muNewSection;
                lpSection = GetSection(lpHull, luHull, luSection);

                lfParamAlong        = 0.0f;
                luSegmentAlong      = 0;
                lfDistanceToObject -= lfDistanceToEndOfSection;

                lfDistanceToEndOfSection =
                    lpSection->CalcDistanceFromEndOfSection(lfParamAlong, luSegmentAlong,
                                                            GetRungLengthsForSection(lpHull, lpSection, luHull, luSection));

                if (lfDistanceToObject <= lfDistanceToEndOfSection)
                {
                    break;
                }
            }
            else if (lpPlan->muType == ParamPlan::E_TYPE_NONE)
            {
                break;
            }
        }
    }

    const f32 lfEstimatedObjectParam =
        lpSection->CalcParamFromStartParamAndDistanceAlongSection(
            lfParamAlong, lfDistanceToObject, GetRungLengthsForSection(lpHull, lpSection, luHull, luSection));

    // 0x8291B7F0..0x8291B828: the segment's two rungs, straight from the hull's table.
    const s32 liRung = lpSection->GetGlobalRungForSegment(lfEstimatedObjectParam, static_cast<u32>(lfEstimatedObjectParam));
    const LaneRung* lpRung = lpHull->mpaRungs + liRung;

    Vector3 lEstimatedPosition;
    Vector3 lEstimatedDirection;
    Vector3 lEstimatedRight;
    lpSection->CalcTransformAtParameter(lpRung[0], lpRung[1], lfEstimatedObjectParam, static_cast<u32>(lfEstimatedObjectParam),
                                        lEstimatedPosition, lEstimatedDirection, lEstimatedRight);

    lrOutPredictedPos = lEstimatedPosition;
    return rw::math::vpu::Dot(lObjectPos - lEstimatedPosition, lEstimatedRight);
}

// @0x82918748 (:1081). Four fuzzy envelope sets scored against the four inputs, then the lanes combined into two rules.
// 0x82918924 / 0x82918950: a game mode that allows hardcore swerving takes envelope 2 of the closing speed ("approaching at
// all"), otherwise envelope 3 ("approaching fast"); a vehicle already in an extreme swerve gets mTuneLimits.w on rule 0.
void UpdateVehiclesJob::ProcessSwervingRules(VecFloat* lpafOutputs,
                                             VecFloat lfDistance,
                                             VecFloat lfClosingSpeed,
                                             VecFloat lfLanePos,
                                             VecFloat lfAngleDot,
                                             bool lbIsExtremeSwerving,
                                             bool lbAllowsHardcoreSwerving) const
{
    const rw::math::vpu::MaskScalar lbHardcore(lbAllowsHardcoreSwerving);
    const rw::math::vpu::MaskScalar lbExtreme(lbIsExtremeSwerving);

    UPDATEVEHICLESJOB_ASSERT(lpafOutputs, 1081, "lpafOutputs");

    Vector4 lDistanceScores     = mDistanceEnvelopes.CalcScores(lfDistance);
    Vector4 lClosingSpeedScores = mClosingSpeedEnvelopes.CalcScores(lfClosingSpeed);
    Vector4 lLanePosScores      = mLanePosEnvelopes.CalcScores(lfLanePos);
    Vector4 lAngleScores        = mAngleEnvelopes.CalcScores(lfAngleDot);

    // ARTIST splats each lane index anew (0x82918908..0x8291897C) and stores rule 1 (0x829189A4) before rule 0 (0x829189B0).
    const VecFloat lfApproaching  = rw::math::vpu::Select(lbHardcore, lClosingSpeedScores[2], lClosingSpeedScores[3]);
    const VecFloat lfExtremeBonus = rw::math::vpu::Select(lbExtreme, mTuneLimits[3], rw::math::vpu::GetVecFloat_Zero());

    lpafOutputs[1] = FuzzyAND(lDistanceScores[0], lLanePosScores[1]);
    lpafOutputs[0] = FuzzyAND(lDistanceScores[1], FuzzyAND(lLanePosScores[2], FuzzyAND(lAngleScores[0], lfApproaching)))
                     + lfExtremeBonus;

    // 0x829189B4..0x82918A0C: both rules are offset by the crash slider.
    lpafOutputs[0] -= mpParams->mfCrashSliderFinalValue;
    lpafOutputs[1] -= mpParams->mfCrashSliderFinalValue;
}

// @0x8291CF18 (:826..:928). The fuzzy swerve controller. An orphaned half keeps whatever it was already doing.
f32 UpdateVehiclesJob::CalcSwerveAmount(Vector3 lRaceCarPosition,
                                        Vector3 lRaceCarVelocity,
                                        Vector3 lRaceCarDirection,
                                        VecFloat lfRaceCarSpeed,
                                        bool* lpbOutIsExtreme,
                                        bool* lpbOutIsNormalPhysical) const
{
    UPDATEVEHICLESJOB_ASSERT(lpbOutIsExtreme, 826, "lpbOutIsExtreme");
    UPDATEVEHICLESJOB_ASSERT(lpbOutIsNormalPhysical, 827, "lpbOutIsNormalPhysical");

    const Vehicle* lpVehicle = GetCurrentVehicle();
    if (lpVehicle->IsOrphan())
    {
        *lpbOutIsExtreme = false;
        return lpVehicle->GetSwerveAmount().GetFloat();
    }

    const Vector3 lPos   = GetCurrentVehicleTransform().Pos();
    const Vector3 lAt    = GetCurrentVehicleTransform().At();
    const Vector3 lRight = GetCurrentVehicleTransform().Right();

    // The distance, negative for a race car behind the vehicle.
    const Vector3 lDiff = lRaceCarPosition - lPos;
    Vector3 lDirectionToRaceCar;
    const VecFloat lfDistance = rw::math::vpu::NormalizeReturnMagnitude(lDiff, lDirectionToRaceCar);
    const VecFloat lfSignedDistance = rw::math::vpu::Select(
        rw::math::vpu::CompLessThan(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::Dot(lDiff, lAt)), lfDistance, -lfDistance);
    const VecFloat lfAngleDot = rw::math::vpu::Dot(lRaceCarDirection, lAt);

    // 0x8291D16C: envelope 0 of the distance set is the whole gate.
    if (!(mDistanceEnvelopes.CalcScore(0, lfSignedDistance) > rw::math::vpu::GetVecFloat_Zero()))
    {
        return 0.0f;
    }

    const VecFloat lfClosingSpeed =
        rw::math::vpu::Dot(lAt * lpVehicle->GetSpeed() - lRaceCarVelocity, lDirectionToRaceCar);

    Vector3 lPredictedPos;
    VecFloat lfRCLanePos;
    lfRCLanePos = GetObjectEstimatedDistanceToLaneCenterAccordingToParam(lRaceCarPosition, lPredictedPos);
    UPDATEVEHICLESJOB_ASSERT(rw::math::fpu::IsValid(lfRCLanePos.GetFloat()), 885, "RwMath::fpu::IsValid( lfRCLanePos )");

    VecFloat lfSwerveDirection = -rw::math::fpu::Sgn(lfRCLanePos);
    UPDATEVEHICLESJOB_ASSERT(rw::math::fpu::IsValid(lfSwerveDirection.GetFloat()), 888, "RwMath::fpu::IsValid( lfSwerveDirection )");

    // 0x8291D334: the magnitude replaces the signed lane position in its register; 0x8291D340 reads the mode's flag
    // before 0x8291D344 asks for the manoeuvre.
    lfRCLanePos = rw::math::fpu::Abs(lfRCLanePos);
    const bool lbAllowsHardcoreSwerving = mpParams->mbGameModeAllowsHardcoreSwerving;
    const bool lbIsExtremeSwerving = lpVehicle->GetCurrentManoeuvre() == Vehicle::E_MANOEUVRE_EXTREME_SWERVE;

    VecFloat lafOutputs[2];
    ProcessSwervingRules(lafOutputs,
                         lfSignedDistance,
                         lfClosingSpeed,
                         lfRCLanePos,
                         lfAngleDot,
                         lbIsExtremeSwerving,
                         lbAllowsHardcoreSwerving);

    bool lbIsExtreme = false;
    f32 lfSwerveAmount;

    if (lafOutputs[0] + 0.01f /* 0x82100A6C */ > lafOutputs[1])
    {
        lfSwerveAmount = lafOutputs[0] * VecFloat(mTuneSwerve[0]);
        if (lafOutputs[0] > 0.0f)
        {
            lbIsExtreme = true;

            // 0x8291D490: close enough to steer for the side the race car will pass on.
            if (VecFloat(mTuneMove[3]) > rw::math::vpu::Magnitude(lDiff))
            {
                const VecFloat lfDistanceAlong = rw::math::vpu::Dot(lAt, lDiff);
                const VecFloat lfRelativeSpeed = rw::math::vpu::Select(
                    rw::math::vpu::CompNotEqual(lpVehicle->GetSpeed() + lfRaceCarSpeed, rw::math::vpu::GetVecFloat_Zero()),
                    lpVehicle->GetSpeed() * rw::math::vpu::ReciprocalFast(lpVehicle->GetSpeed() + lfRaceCarSpeed),
                    rw::math::vpu::GetVecFloat_Zero());
                UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lfRelativeSpeed), 921, "RwMath::IsValid( lfRelativeSpeed )");

                const Vector3 lPredictedPos = lPos + lAt * lfRelativeSpeed * lfDistanceAlong;
                UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lPredictedPos), 923, "RwMath::IsValid( lPredictedPos )");

                const VecFloat lfDistToRight = GetLineLineIntersectionParamXZ(lRight, lPredictedPos, lRaceCarDirection, lRaceCarPosition);
                UPDATEVEHICLESJOB_ASSERT(rw::math::vpu::IsValid(lfDistToRight), 925, "RwMath::IsValid( lfDistToRight )");

                lfSwerveDirection = -rw::math::fpu::Sgn(lfDistToRight);
                UPDATEVEHICLESJOB_ASSERT(rw::math::fpu::IsValid(lfSwerveDirection.GetFloat()), 928, "RwMath::fpu::IsValid( lfSwerveDirection )");
            }
        }
    }
    else
    {
        lfSwerveAmount = lafOutputs[1] * VecFloat(mTuneLimits[2]);
    }

    // 0x8291D794: a param driving around an obstruction always swerves fully, as a normal physical vehicle.
    if (GetCurrentParam()->miBehaviour == Param::KI_BEHAVIOUR_DRIVING_AROUND_OBSTRUCTION)
    {
        *lpbOutIsExtreme = false;
        *lpbOutIsNormalPhysical = true;
        return lfSwerveDirection * 1.0f;
    }

    *lpbOutIsExtreme = lbIsExtreme;
    return lfSwerveDirection * lfSwerveAmount;
}

// @0x8291B870 (:1123/:1124). The swerve timer / hysteresis over the amount CalcSwerveAmount
// just produced.
void UpdateVehiclesJob::UpdateSwerveState(Vector3 lRaceCarPosition,
                                          f32* lpfUpdatedSwerveAmount,
                                          bool* lpbUpdatedExtremeSwerve)
{
    UPDATEVEHICLESJOB_ASSERT(lpfUpdatedSwerveAmount, 1123, "lpfUpdatedSwerveAmount");
    UPDATEVEHICLESJOB_ASSERT(lpbUpdatedExtremeSwerve, 1124, "lpbUpdatedExtremeSwerve");

    f32 lfSwerveAmount = *lpfUpdatedSwerveAmount;
    const f32 lfRequested = lfSwerveAmount;
    Vehicle* lpVehicle = GetCurrentVehicle();

    if (*lpbUpdatedExtremeSwerve)
    {
        if (lpVehicle->GetCurrentManoeuvre() == Vehicle::E_MANOEUVRE_EXTREME_SWERVE)
        {
            // 0x8291B9A4: wind the negative countdown up toward 0, never past it.
            const f32 lfSimTimeStep = mpParams->mfSimTimeStep;
            lpVehicle->SetSwerveTime(rw::math::fpu::Min(lpVehicle->GetSwerveTime() + lfSimTimeStep, 0.0f));

            if (rw::math::fpu::Sgn(lfRequested) != rw::math::fpu::Sgn(lpVehicle->GetSwerveAmount()))
            {
                if (lpVehicle->GetSwerveTime() < 0.0f)
                {
                    lfSwerveAmount = lpVehicle->GetSwerveAmount().GetFloat();
                    *lpfUpdatedSwerveAmount = lpVehicle->GetSwerveAmount().GetFloat();
                }
                else
                {
                    lpVehicle->SetSwerveTime(-0.2f /* 0x82020A84 */);
                }
            }
        }
        else
        {
            lpVehicle->SetWantsToExtremeSwerve(true);
            lpVehicle->SetSwerveTime(-0.2f /* 0x82020A84 */);
        }

        lpVehicle->SetSwerveAmount(lfSwerveAmount);
        return;
    }

    // 0x8291BAC4: an extreme-swerving car whose countdown is still negative restarts its hold at mTuneSwerve.y.
    if (lpVehicle->GetCurrentManoeuvre() == Vehicle::E_MANOEUVRE_EXTREME_SWERVE && lpVehicle->GetSwerveTime() < 0.0f)
    {
        lpVehicle->SetSwerveTime(VecFloat(mTuneSwerve[1]).GetFloat());
    }

    if (lpVehicle->GetSwerveTime() > 0.0f)
    {
        const f32 lfSimTimeStep = mpParams->mfSimTimeStep;
        lpVehicle->SetSwerveTime(rw::math::fpu::Max(lpVehicle->GetSwerveTime() - lfSimTimeStep, 0.0f));
    }
    else if (lpVehicle->GetSwerveTime() < 0.0f)
    {
        const f32 lfSimTimeStep = mpParams->mfSimTimeStep;
        lpVehicle->SetSwerveTime(lpVehicle->GetSwerveTime() + lfSimTimeStep);
        if (lpVehicle->GetSwerveTime() >= 0.0f)
        {
            lpVehicle->SetSwerveTime(KF_VEHICLE_TIME_FOR_NEW_SWERVE);
            lpVehicle->SetSwerveAmount(lfSwerveAmount);
        }
    }

    if (lpVehicle->GetCurrentManoeuvre() == Vehicle::E_MANOEUVRE_EXTREME_SWERVE)
    {
        if (lpVehicle->GetSwerveTime() <= 0.0f)
        {
            lpVehicle->SetWantsToExtremeSwerve(false);
        }
        else
        {
            *lpbUpdatedExtremeSwerve = true;
            *lpfUpdatedSwerveAmount = lpVehicle->GetSwerveAmount().GetFloat();
            return;
        }
    }

    // 0x8291BBB8..0x8291BBD8: IsZero against EPSILON (0x82100800), not against 0.
    if (!rw::math::fpu::IsZero(lfRequested))
    {
        // 0x8291BBE8: a vehicle that is not already swerving starts a fresh hold.
        if (rw::math::vpu::IsZero(lpVehicle->GetSwerveAmount()))
        {
            lpVehicle->SetSwerveTime(KF_VEHICLE_TIME_FOR_NEW_SWERVE);
            lpVehicle->SetSwerveAmount(lfSwerveAmount);
        }

        if (lpVehicle->GetSwerveTime() > 0.0f)
        {
            // Holding: only a request of the same sign gets through.
            if (rw::math::fpu::Sgn(lfRequested) != rw::math::vpu::Sgn(lpVehicle->GetSwerveAmount()))
            {
                lfSwerveAmount = lpVehicle->GetSwerveAmount().GetFloat();
                *lpfUpdatedSwerveAmount = lpVehicle->GetSwerveAmount().GetFloat();
            }
        }
        else if (rw::math::fpu::Sgn(lfRequested) != rw::math::vpu::Sgn(lpVehicle->GetSwerveAmount()))
        {
            // 0x8291BDD4: a change of side costs a negative lockout that grows with the race car's distance (1 / 60, 0x820139F8).
            const f32 lfDistance = rw::math::vpu::Magnitude(lRaceCarPosition - GetCurrentVehicleTransform().Pos());
            lpVehicle->SetSwerveTime(-rw::math::fpu::Clamp(lfDistance * (KF_VEHICLE_MAX_CHANGE_SWERVE_DIRECTION_TIME / 60.0f),
                                                           KF_VEHICLE_MIN_CHANGE_SWERVE_DIRECTION_TIME,
                                                           KF_VEHICLE_MAX_CHANGE_SWERVE_DIRECTION_TIME));
        }
        else
        {
            lpVehicle->SetSwerveAmount(lfSwerveAmount);
            lpVehicle->SetSwerveTime(0.0f);
        }
    }
    else
    {
        lpVehicle->SetSwerveAmount(rw::math::vpu::GetVecFloat_Zero());
        lpVehicle->SetSwerveTime(0.0f);
        *lpfUpdatedSwerveAmount = 0.0f;
    }
}

} // namespace BrnTraffic
