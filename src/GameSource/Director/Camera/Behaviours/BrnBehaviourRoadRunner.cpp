// ============================================================================
// GameSource/Director/Camera/Behaviours/BrnBehaviourRoadRunner.cpp
//
// BrnDirector::Camera::BehaviourRoadRunner -- THE DJ FLY-BY CAMERA BEHAVIOUR.
//
// Bodied here:
//   BehaviourRoadRunner::Construct           @0x8222BCE0   (full field sweep)
//   BehaviourRoadRunner::Prepare             @0x8220F748   (full float sweep; returns true)
//   BehaviourRoadRunner::Reverse             (BrnBehaviourRoadRunner.h:331, inlined on console)
//   BehaviourRoadRunner::GetName             @0x821FB130
//   BehaviourRoadRunner::GetParameters / SetParameters
//   BehaviourRoadRunner::Update              @0x82247E98
//   BehaviourRoadRunner::PostCollisionUpdate @0x8220F850
//   TrafficLaneTruck::GetTransform           @0x821F53D8
//   TrafficLaneTruck::GetLocalAngularVelocity@0x821F5470
//   TrafficLaneTruck::GetLinearVelocity      @0x821F54E0
// ============================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Camera/Behaviours/BrnBehaviourRoadRunner.cpp"
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourRoadRunner.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include <cstddef>   // offsetof
#define CGS_ARTIST_BRNBEHAVIOURROADRUNNER_FILE "..\\..\\..\\GameSource\\Director/Camera/Behaviours/BrnBehaviourRoadRunner.h"
// The lane graph the truck walks (TrafficLaneTruck::Prepare / CalcTransformFromLanePosition).
// BrnTrafficSection.h MUST precede BrnTrafficHull.h: it sets BRNTRAFFIC_SECTION_DEFINED so the
// real 48-byte Section wins over Hull.h's placeholder (the same ordering BrnDirectorWorldMap.cpp
// documents).
#include "SharedClasses/Traffic/BrnTrafficDataResourceType.h"   // BrnTraffic::TrafficData::GetHull
#include "SharedClasses/Traffic/BrnTrafficSection.h"            // BrnTraffic::Section::CalcDirectionAtParameter
#include "SharedClasses/Traffic/BrnTrafficHull.h"               // BrnTraffic::Hull::GetSection / mpaRungs
#include "SharedClasses/World/BrnCollisionTag.h"                // BrnWorld::CollisionTag
#include "rw/math/vpu/vector3_operation.h"                      // operator+ (lane point + direction)
#include "rw/math/vpu/matrix44affine_operation.h"               // SLerp / Mult / InverseOfMatrixWithOrthonormal3x3
#include "rw/math/fpu/scalar_operation.h"                       // rw::math::fpu::IsZero (the timestep guard)
#include <cmath>                                                // std::floor (the lane walkers)
#include "GameShared/GameClasses/Numeric/CgsReciprocal.h"       // NewtonRaphsonReciprocal (the fixation box)
#include "GameSource/Director/Utils/BrnSceneQueryInterface.h"   // LineTestNearest / LineTestFine
#include "GameSource/World/BrnEntityTypes.h"                    // E_ENTITYTYPE_TRAFFIC_VEHICLE
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"   // GetVehicleSpecies

namespace BrnDirector
{
namespace Camera
{

// Pin the asm-attested member offsets the accessors sample. Every member of the truck is
// size-stable (no pointers), so these hold exactly on the host too.
CGS_STATIC_ASSERT((offsetof(TrafficLaneTruck, mTransform)            == 0x20), "transform @ +0x20");
CGS_STATIC_ASSERT((offsetof(TrafficLaneTruck, mLocalAngularVelocity) == 0x60), "angular velocity @ +0x60");
CGS_STATIC_ASSERT((offsetof(TrafficLaneTruck, mLinearVelocity)       == 0x70), "linear velocity @ +0x70");
CGS_STATIC_ASSERT((offsetof(TrafficLaneTruck, mfSpeed)               == 0x80), "speed @ +0x80");
CGS_STATIC_ASSERT((offsetof(TrafficLaneTruck, mbPrepared)            == 0x8C), "mbPrepared @ +0x8C");

// ----------------------------------------------------------------------------
// TrafficLaneTruck::CalcTransformFromLanePosition @0x8222A640
//
// Build the truck's world transform from its current lane position: sample the lane's forward
// direction at the current (section, rung, parameter) and make a look-at frame from the lane
// point toward point + direction.
//
//   assert(worldMap.meLoadingState == E_LOADING_STATE_LOADED)   // BrnDirectorWorldMap.h:93
//   hull    = trafficData->mpapHulls[mLanePosition.muHullIndex] // *(4*(this+24) + *(td+12))
//   section = Hull::GetSection(hull, mLanePosition.muSection)   // *(this+28)
//   section->CalcDirectionAtParameter(hull->mpaRungs /*hull+20*/,
//                                     broadcast(mLanePosition.mfParamAlongSection /*this+20*/),
//                                     mLanePosition.muRung /*this+29*/, lDirection)
//   mTransform /*this+32*/ = Utils::CreateLookAt(mLanePosition.mPosition,
//                                                mLanePosition.mPosition + lDirection)
//     (the vaddfp of v1 = *this+0 and v0 = lDirection feeds CreateLookAt's second vector arg;
//      its 4-row sret is then copied row-by-row into this+0x20..0x50)
// ----------------------------------------------------------------------------
void TrafficLaneTruck::CalcTransformFromLanePosition(const BrnDirector::WorldMap& lWorldMap)
{
    const BrnTraffic::Hull*    lpHull    = lWorldMap.GetTrafficHullData()[mLanePosition.muHullIndex];
    const BrnTraffic::Section* lpSection = lpHull->GetSection(mLanePosition.muSection);

    rw::math::vpu::Vector3 lDirection;
    lpSection->CalcDirectionAtParameter(lpHull->mpaRungs, mLanePosition.mfParamAlongSection, mLanePosition.muRung,
                                        lDirection);

    mTransform = Utils::CreateLookAt(mLanePosition.mPosition, mLanePosition.mPosition + lDirection);
}

// ============================================================================
// TrafficLaneTruck::Construct (DWARF .cpp:44), inlined in BehaviourRoadRunner::Construct (0x8222BD84..0x8222BD90).
// ============================================================================
void TrafficLaneTruck::Construct()
{
    mbPrepared            = false;
    mLanePosition.mbValid = false;
    mfSpeed               = 0.0f;
}

// ----------------------------------------------------------------------------
// TrafficLaneTruck::Prepare @0x82247A08 -- seat the truck on the lane nearest lPoint.
//
//   mLanePosition = worldMap.GetLanePositionNearestPoint(lPoint);   // 4 QWORD copies (32B)
//   if (!mLanePosition.mbValid /*this+30*/) return false;           // li r3,0
//   CalcTransformFromLanePosition(worldMap);
//   mLocalAngularVelocity /*this+96*/  = 0;      // stvx128 v0 (vspltisw 0)
//   mLinearVelocity       /*this+112*/ = 0;      // stvx128 v0
//   mfSpeed               /*this+128*/ = 20.0f;
//   mfTransformBlendAmount/*this+132*/ = 0.1f;
//   mfBlendDistance       /*this+136*/ = 20.0f;
//   mbPrepared            /*this+140*/ = true;
//   return true;
//
// The statements follow DWARF's member declaration order (BrnBehaviourRoadRunner.h:129 mfSpeed, :130
// mfTransformBlendAmount, :131 mfBlendDistance, :133 mbPrepared); ARTIST's bytes (the bool store last, its
// `li r11,1` after the 0.1f load) need that order, where the old 20 / 20 / 0.1 order hoisted the bool store.
//
// ⭐ THIS IS THE FUNCTION THE WHOLE LANE-DATA CAMPAIGN WAS FOR. Its one gate is
// mLanePosition.mbValid, which GetLanePositionNearestPoint only raises when the world map's
// TrafficData is really loaded -- which it now is (WorldMap::LoadData is live).
// ----------------------------------------------------------------------------
bool TrafficLaneTruck::Prepare(const BrnDirector::WorldMap& lrWorldMap,
                               rw::math::vpu::Vector3 lPoint)
{
    mLanePosition = lrWorldMap.GetLanePositionNearestPoint(lPoint);

    if (!mLanePosition.mbValid)
        return false;

    CalcTransformFromLanePosition(lrWorldMap);

    // DWARF BrnBehaviourRoadRunner.cpp:60 lists rw::math::vpu::Vector3::SetZero twice and no constructor.
    mLocalAngularVelocity.SetZero();
    mLinearVelocity.SetZero();
    mfSpeed                = 20.0f;
    mfTransformBlendAmount = 0.1f;
    mfBlendDistance        = 20.0f;
    mbPrepared             = true;
    return true;
}

// ============================================================================
// ⭐ THE LANE MOTION.  PickSplitToTake / MoveAlongTrafficLane{,Forwards,Backwards} /
// TrafficLaneTruck::Update -- the chain that actually MOVES the fly-by camera.
//
// All four walkers are STATIC on the console: the first argument register holds the preferred
// DIRECTION, not a `this` (asm 0x82247B98 `li r3, 1` right before the call). They take the
// lane position and the transform as out-parameters instead of mutating members, which is why
// Update can run two independent walks (one at the frame's distance, one further ahead) off
// the same starting position.
// ============================================================================

// ----------------------------------------------------------------------------
// PickSplitToTake @0x821FAE58 -- which way to continue when a section runs out.
//
//   assert(lePreferredDirection < E_DIRECTIONS_COUNT)   (:161)
//   assert(lpOutSection) (:162)  assert(lpOutHull) (:163)  assert(lpOutDirection) (:164)
//   leDir = lePreferredDirection
//   if (mauForwardSections[leDir] == 0xFF) { leDir = E_DIR_LEFT;
//   if (mauForwardSections[leDir] == 0xFF) { leDir = E_DIR_RIGHT;
//   if (mauForwardSections[leDir] == 0xFF) { leDir = E_DIR_STRAIGHT_ON;
//   if (mauForwardSections[leDir] == 0xFF) { *lpOutSection = 0xFF; *lpOutHull = 0xFFFF; return; }}}}
//   *lpOutSection   = mauForwardSections[leDir];
//   *lpOutHull      = mauForwardHulls[leDir];       // asm `(leDir+4)*2` off the section base
//   *lpOutDirection = leDir;
//
// The asm walks the fallbacks in the order 1, 2, 0 regardless of what was preferred (it
// re-tests the preferred one if it happens to be 1 or 2 -- harmless, and reproduced).
// ----------------------------------------------------------------------------
void TrafficLaneTruck::PickSplitToTake(const BrnTraffic::Section& lrSection,
                                       BrnTraffic::Directions lePreferredDirection,
                                       u8* lpOutSection, u16* lpOutHull, u8* lpOutDirection)
{
    CGS_ASSERT_AT(lePreferredDirection < BrnTraffic::E_DIRECTIONS_COUNT,
               "lePreferredDirection < BrnTraffic::E_DIRECTIONS_COUNT", CGS_ARTIST_FILE, 161);
    CGS_ASSERT_AT(lpOutSection != 0, "lpOutSection", CGS_ARTIST_FILE, 162);
    CGS_ASSERT_AT(lpOutHull != 0, "lpOutHull", CGS_ARTIST_FILE, 163);
    CGS_ASSERT_AT(lpOutDirection != 0, "lpOutDirection", CGS_ARTIST_FILE, 164);

    if (lrSection.mauForwardSections[lePreferredDirection] == 0xFF)
    {
        lePreferredDirection = BrnTraffic::E_DIR_LEFT;
        if (lrSection.mauForwardSections[lePreferredDirection] == 0xFF)
        {
            lePreferredDirection = BrnTraffic::E_DIR_RIGHT;
            if (lrSection.mauForwardSections[lePreferredDirection] == 0xFF)
            {
                lePreferredDirection = BrnTraffic::E_DIR_STRAIGHT_ON;
                if (lrSection.mauForwardSections[lePreferredDirection] == 0xFF)
                {
                    *lpOutSection = 0xFF;
                    *lpOutHull    = 0xFFFF;
                    return;
                }
            }
        }
    }

    *lpOutSection   = lrSection.mauForwardSections[lePreferredDirection];
    *lpOutHull      = lrSection.mauForwardHulls[lePreferredDirection];
    *lpOutDirection = static_cast<u8>(lePreferredDirection);
}

// ----------------------------------------------------------------------------
// PickSplitToTakeBackwards @0x821FAF90 -- the identical machine over the BACKWARD tables
// (mauBackwardSections @+0x17 / mauBackwardHulls @+0x0E, the asm's `(leDir+7)*2`). Assert
// lines :207/:208/:209/:210.
// ----------------------------------------------------------------------------
void TrafficLaneTruck::PickSplitToTakeBackwards(const BrnTraffic::Section& lrSection,
                                                BrnTraffic::Directions lePreferredDirection,
                                                u8* lpOutSection, u16* lpOutHull,
                                                u8* lpOutDirection)
{
    CGS_ASSERT_AT(lePreferredDirection < BrnTraffic::E_DIRECTIONS_COUNT,
               "lePreferredDirection < BrnTraffic::E_DIRECTIONS_COUNT", CGS_ARTIST_FILE, 207);
    CGS_ASSERT_AT(lpOutSection != 0, "lpOutSection", CGS_ARTIST_FILE, 208);
    CGS_ASSERT_AT(lpOutHull != 0, "lpOutHull", CGS_ARTIST_FILE, 209);
    CGS_ASSERT_AT(lpOutDirection != 0, "lpOutDirection", CGS_ARTIST_FILE, 210);

    if (lrSection.mauBackwardSections[lePreferredDirection] == 0xFF)
    {
        lePreferredDirection = BrnTraffic::E_DIR_LEFT;
        if (lrSection.mauBackwardSections[lePreferredDirection] == 0xFF)
        {
            lePreferredDirection = BrnTraffic::E_DIR_RIGHT;
            if (lrSection.mauBackwardSections[lePreferredDirection] == 0xFF)
            {
                lePreferredDirection = BrnTraffic::E_DIR_STRAIGHT_ON;
                if (lrSection.mauBackwardSections[lePreferredDirection] == 0xFF)
                {
                    *lpOutSection = 0xFF;
                    *lpOutHull    = 0xFFFF;
                    return;
                }
            }
        }
    }

    *lpOutSection   = lrSection.mauBackwardSections[lePreferredDirection];
    *lpOutHull      = lrSection.mauBackwardHulls[lePreferredDirection];
    *lpOutDirection = static_cast<u8>(lePreferredDirection);
}

// ----------------------------------------------------------------------------
// MoveAlongTrafficLaneForwards @0x8222A728
//
// Consume lfDistToMove one lane segment at a time, taking a split whenever the section runs
// out, then sample the reached parameter into lpTransformOut.
//
//   assert(lpPositionInOut->mbValid)                              (:275)
//   lpHull   = lWorldMap.GetTrafficHullData(lpPositionInOut->muHullIndex)
//   lpSection= lpHull->GetSection(lpPositionInOut->muSection)
//   lfParamAlong  = lpPositionInOut->mfParamAlongSection          (lfs 0x14(r19))
//   luCurrentRung = lpPositionInOut->muRung                       (lbz 0x1D(r19))
//   lpaCumulativeLengths = lpHull->GetRungLengthsForSection(lpSection)
//   lfSegmentLength = lpaCumulativeLengths[rung+1] - lpaCumulativeLengths[rung]
//   luNumSegments   = lpSection->GetNumSegments()
//   assert(lfDistToMove >= 0.0f)                                  (:286)
//   for (;;) {
//       assert(luCurrentRung == (u32)lfParamAlong)                (:290) "Current rung got out of sync: r=..., p=..."
//       lfLocalParam = lfParamAlong - Floor(lfParamAlong)          (:293)  the two-fsel PPC floor
//       lfRemainingInCurrentSegment = (0.999f - lfLocalParam) * lfSegmentLength   (:295)
//       if (lfRemainingInCurrentSegment > lfDistToMove) break;
//       lfDistToMove -= lfRemainingInCurrentSegment;
//       ++luCurrentRung;
//       lfParamAlong = Floor(lfParamAlong + 1.0f);
//       assert(luCurrentRung == (u32)lfParamAlong)                (:328) "...out of sync(2)..."
//       if (luCurrentRung >= luNumSegments) {                      (:333-:336)
//           PickSplitToTake(*lpSection, lePreferredDirection, &luNewSection, &luNewHull, &luNewDirection);
//           if (luNewSection == 0xFF || luNewHull == 0xFFFF) { <identity + invalidate>; return; }
//           lfParamAlong = 0.0f; luCurrentRung = 0;
//           lpPositionInOut->muSection = luNewSection;             (stb 0x1C)
//           if (luNewHull != lpPositionInOut->muHullIndex) {       (stw 0x18)
//               lpPositionInOut->muHullIndex = luNewHull;
//               assert(luNewHull < lWorldMap.GetNumTrafficHulls())  (:360) "New hull is out of bounds:"
//               lpHull = lWorldMap.GetTrafficHullData(lpPositionInOut->muHullIndex);
//           }
//           assert(luNewSection < lpHull->muNumSections)            (:365) "New section is out of bounds:"
//           lpSection = lpHull->GetSection(luNewSection);
//           lpaCumulativeLengths = lpHull->GetRungLengthsForSection(lpSection);
//           luNumSegments = lpSection->GetNumSegments();
//       }
//       lfSegmentLength = lpaCumulativeLengths[rung+1] - lpaCumulativeLengths[rung];
//   }
//   lfLocalParamDelta = lfDistToMove / lfSegmentLength;            (:300)
//   lfNewParam        = lfLocalParamDelta + lfParamAlong;          (:301)
//   lpSection->CalcTransformAtParameter(lpHull->mpaRungs, lfNewParam, luCurrentRung,
//                                       lNewPosition, lNewAt, lNewRight);            (:303-:305)
//   assert(lfNewParam < (f32)lpSection->GetNumSegments())          (:315)
//   *lpTransformOut = Utils::CreateLookAt(lNewPosition, lNewPosition + lNewAt);
//   assert(lfNewParam >= 0.0f)                                     (:375)
//   lpPositionInOut->mfParamAlongSection = lfNewParam;             (stfs 0x14)
//   lpPositionInOut->muRung              = (u8)lfNewParam;         (fctidz + stb 0x1D)
//
// NOTE (faithful, and load-bearing for the camera): the walker does NOT write
// lpPositionInOut->mPosition. The reached point leaves through lpTransformOut's translation
// row; mPosition stays at whatever seated the lane. Update below reads the transform, never
// the stale mPosition.
// FLAG (VMX->portable): the console open-codes floor() as the classic PPC two-fsel magic-
// constant dance (dbl_82001CA0/CA8/CB0/CB8 == +/-2^52 and the 0/1 correction pair); that IS
// rw::math::fpu::Floor<float>, which the DWARF names in this exact spot, so it is written as
// std::floor.
// ----------------------------------------------------------------------------
void TrafficLaneTruck::MoveAlongTrafficLaneForwards(
        BrnTraffic::Directions lePreferredDirection,
        const BrnDirector::WorldMap& lWorldMap,
        f32 lfDistToMove,
        BrnDirector::WorldMap::LanePosition* lpPositionInOut,
        rw::math::vpu::Matrix44Affine* lpTransformOut)
{
    CGS_ASSERT_AT(lpPositionInOut->mbValid, "lpPositionInOut->mbValid", CGS_ARTIST_FILE, 275);

    const BrnTraffic::Hull*    lpHull    = lWorldMap.GetTrafficHullData()[lpPositionInOut->muHullIndex];
    const BrnTraffic::Section* lpSection = lpHull->GetSection(lpPositionInOut->muSection);

    f32        lfParamAlong         = lpPositionInOut->mfParamAlongSection;
    u32        luCurrentRung        = lpPositionInOut->muRung;
    const f32* lpaCumulativeLengths = lpHull->GetRungLengthsForSection(lpPositionInOut->muSection);
    f32        lfSegmentLength      = lpaCumulativeLengths[luCurrentRung + 1] - lpaCumulativeLengths[luCurrentRung];
    u32        luNumSegments        = lpSection->GetNumSegments();

    CGS_ASSERT_AT(lfDistToMove >= 0.0f, "lfDistToMove >= 0.0f", CGS_ARTIST_FILE, 286);

    for (;;)
    {
        CGS_ASSERT_STREAM_AT(luCurrentRung == static_cast<u32>(lfParamAlong),
                             "Current rung got out of sync: r=" << luCurrentRung << ", p=" << lfParamAlong,
                             CGS_ARTIST_FILE, 290);

        const f32 lfLocalParam                = lfParamAlong - rw::math::fpu::Floor(lfParamAlong);
        const f32 lfRemainingInCurrentSegment = (0.999f /* 0x82008984 */ - lfLocalParam) * lfSegmentLength;

        if (lfRemainingInCurrentSegment > lfDistToMove)
        {
            const f32 lfLocalParamDelta = lfDistToMove / lfSegmentLength;
            const f32 lfNewParam        = lfLocalParamDelta + lfParamAlong;

            rw::math::vpu::Vector3 lNewPosition;
            rw::math::vpu::Vector3 lNewAt;
            rw::math::vpu::Vector3 lNewRight;
            lpSection->CalcTransformAtParameter(lpHull->mpaRungs, lfNewParam, luCurrentRung,
                                                lNewPosition, lNewAt, lNewRight);

            lfParamAlong = lfNewParam;
            CGS_ASSERT_AT(lfParamAlong < static_cast<f32>(lpSection->GetNumSegments()),
                          "lfParamAlong < (float32_t) lpSection->GetNumSegments()", CGS_ARTIST_FILE, 315);

            *lpTransformOut = Utils::CreateLookAt(lNewPosition, lNewPosition + lNewAt);
            break;
        }

        lfDistToMove -= lfRemainingInCurrentSegment;
        ++luCurrentRung;
        lfParamAlong = rw::math::fpu::Floor(lfParamAlong + 1.0f);
        CGS_ASSERT_STREAM_AT(luCurrentRung == static_cast<u32>(lfParamAlong),
                             "Current rung got out of sync(2): r=" << luCurrentRung << ", p=" << lfParamAlong,
                             CGS_ARTIST_FILE, 328);

        if (luCurrentRung >= luNumSegments)
        {
            u8  luNewSection;
            u16 luNewHull;
            u8  luNewDirection;
            PickSplitToTake(*lpSection, lePreferredDirection, &luNewSection, &luNewHull, &luNewDirection);

            if (luNewSection == 0xFF || luNewHull == 0xFFFF)
            {
                lpTransformOut->SetIdentity();
                lpTransformOut->wAxis = lpPositionInOut->mPosition;
                lpPositionInOut->mbValid = false;
                return;
            }

            lfParamAlong  = 0.0f;
            luCurrentRung = 0;
            lpPositionInOut->muSection = luNewSection;

            if (luNewHull != lpPositionInOut->muHullIndex)
            {
                lpPositionInOut->muHullIndex = luNewHull;
                CGS_ASSERT_STREAM_AT(luNewHull < lWorldMap.GetNumTrafficHulls(),
                                     "New hull is out of bounds:" << luNewHull << " max:" << lWorldMap.GetNumTrafficHulls(),
                                     CGS_ARTIST_FILE, 360);
                lpHull = lWorldMap.GetTrafficHullData()[lpPositionInOut->muHullIndex];
            }

            CGS_ASSERT_STREAM_AT(luNewSection < lpHull->muNumSections,
                                 "New section is out of bounds:" << luNewSection << " max:" << lpHull->muNumSections,
                                 CGS_ARTIST_FILE, 365);
            lpSection            = lpHull->GetSection(luNewSection);
            lpaCumulativeLengths = lpHull->GetRungLengthsForSection(luNewSection);
            luNumSegments        = lpSection->GetNumSegments();
        }

        lfSegmentLength = lpaCumulativeLengths[luCurrentRung + 1] - lpaCumulativeLengths[luCurrentRung];
    }

    CGS_ASSERT_AT(lfParamAlong >= 0.0f, "lfParamAlong >= 0.0f", CGS_ARTIST_FILE, 375);
    lpPositionInOut->mfParamAlongSection = lfParamAlong;
    lpPositionInOut->muRung              = static_cast<u8>(lfParamAlong);
}

// ----------------------------------------------------------------------------
// MoveAlongTrafficLaneBackwards @0x8222B100 -- the mirror walk. Same skeleton with three
// sign flips, all read off the asm:
//   * a segment is used up from its START, so the remaining distance is
//     (lfLocalParam - 0.0001) * lfSegmentLength (0x8222B470..0x8222B478; the 0.0001 is
//     flt_82002540, the backward twin of the forward walk's 0.999 end guard);
//   * the rung DECREMENTS and the parameter drops to Floor(param) - 0.0001, just inside the
//     segment it enters (0x8222B488..0x8222B4B4); running out is old rung == 0 (the
//     `lbOffEnd` local DWARF names at :448), not rung >= numSegments;
//   * the split comes from PickSplitToTakeBackwards and the walk resumes at the LAST segment
//     of the new section, parameter (f32)(muNumRungs - 1) - 0.0001 (0x8222B91C..0x8222B944);
//   * the sampled point looks BACKWARD: CreateLookAt(pos, pos - at) (DWARF's call list for
//     this function names rw::math::vpu::operator- where the forward twin names operator+).
// Assert lines :394 (mbValid), :409/:450 (the two out-of-sync messages), :476/:481 (the two
// out-of-bounds messages), :434 / :494 (the parameter range pair).
//
// ⛔ CORRECTED 2026-09-28 (OWNERLIST lane L5): the body carried none of the three 0.0001 guards.
// After the first rung the parameter sat exactly ON the rung (local parameter 0), so every
// iteration consumed ZERO distance and walked on -- rung by rung, section by section -- firing
// both "out of sync" asserts each step: 2.05 million of them in one crash-nav pause
// (scratch/bugtest/runs/menus_pause_camera_driven/20260928_073346).
//
// REACHABILITY: the road runner flies forwards (+3 m/s) until the crash-nav pause turns it about.
// ArbStateCrashNav's ACTIVE_TURNABOUT state calls BehaviourRoadRunner::Reverse (asm @0x8226DF7C) once
// the fly-by is past the 400 m OUTER gate, the speed goes negative, and MoveAlongTrafficLane
// dispatches here. The storm run above reached this arm within three seconds (2 s in ACTIVE, 1 s in
// ACTIVE_TURNABOUT), because its fly-by was seeded near the world origin, 3.5 km from the car.
// ----------------------------------------------------------------------------
void TrafficLaneTruck::MoveAlongTrafficLaneBackwards(
        BrnTraffic::Directions lePreferredDirection,
        const BrnDirector::WorldMap& lWorldMap,
        f32 lfDistToMove,
        BrnDirector::WorldMap::LanePosition* lpPositionInOut,
        rw::math::vpu::Matrix44Affine* lpTransformOut)
{
    CGS_ASSERT_AT(lpPositionInOut->mbValid, "lpPositionInOut->mbValid", CGS_ARTIST_FILE, 394);

    const BrnTraffic::Hull*    lpHull    = lWorldMap.GetTrafficHullData()[lpPositionInOut->muHullIndex];
    const BrnTraffic::Section* lpSection = lpHull->GetSection(lpPositionInOut->muSection);

    f32        lfParamAlong         = lpPositionInOut->mfParamAlongSection;
    u32        luCurrentRung        = lpPositionInOut->muRung;
    const f32* lpaCumulativeLengths = lpHull->GetRungLengthsForSection(lpPositionInOut->muSection);
    f32        lfSegmentLength      = lpaCumulativeLengths[luCurrentRung + 1] - lpaCumulativeLengths[luCurrentRung];
    u32        luNumSegments        = lpSection->GetNumSegments();

    CGS_ASSERT_AT(lfDistToMove >= 0.0f, "lfDistToMove >= 0.0f", CGS_ARTIST_FILE, 405);

    for (;;)
    {
        CGS_ASSERT_STREAM_AT(luCurrentRung == static_cast<u32>(lfParamAlong),
                             "Current rung got out of sync: r=" << luCurrentRung << ", p=" << lfParamAlong,
                             CGS_ARTIST_FILE, 409);

        const f32 lfLocalParam                = lfParamAlong - rw::math::fpu::Floor(lfParamAlong);
        const f32 lfRemainingInCurrentSegment = (lfLocalParam - 0.0001f /* 0x82002540 */) * lfSegmentLength;

        if (lfRemainingInCurrentSegment > lfDistToMove)
        {
            const f32 lfLocalParamDelta = lfDistToMove / lfSegmentLength;
            const f32 lfNewParam        = lfParamAlong - lfLocalParamDelta;

            rw::math::vpu::Vector3 lNewPosition;
            rw::math::vpu::Vector3 lNewAt;
            rw::math::vpu::Vector3 lNewRight;
            lpSection->CalcTransformAtParameter(lpHull->mpaRungs, lfNewParam, luCurrentRung,
                                                lNewPosition, lNewAt, lNewRight);

            lfParamAlong = lfNewParam;
            CGS_ASSERT_AT(lfParamAlong < static_cast<f32>(lpSection->GetNumSegments()),
                          "lfParamAlong < (float32_t) lpSection->GetNumSegments()", CGS_ARTIST_FILE, 435);

            *lpTransformOut = Utils::CreateLookAt(lNewPosition, lNewPosition - lNewAt);
            break;
        }

        lfDistToMove -= lfRemainingInCurrentSegment;
        lfParamAlong = rw::math::fpu::Floor(lfParamAlong) - 0.0001f;

        const bool lbOffEnd = (luCurrentRung == 0);
        --luCurrentRung;
        CGS_ASSERT_STREAM_AT(lbOffEnd || luCurrentRung == static_cast<u32>(lfParamAlong),
                             "Current rung got out of sync(2): r=" << luCurrentRung << ", p=" << lfParamAlong,
                             CGS_ARTIST_FILE, 450);

        if (lbOffEnd)
        {
            u8  luNewSection;
            u16 luNewHull;
            u8  luNewDirection;
            PickSplitToTakeBackwards(*lpSection, lePreferredDirection, &luNewSection, &luNewHull, &luNewDirection);

            if (luNewSection == 0xFF || luNewHull == 0xFFFF)
            {
                lpTransformOut->SetIdentity();
                lpTransformOut->wAxis = lpPositionInOut->mPosition;
                lpPositionInOut->mbValid = false;
                return;
            }

            if (luNewHull != lpPositionInOut->muHullIndex)
            {
                lpPositionInOut->muHullIndex = luNewHull;
                CGS_ASSERT_STREAM_AT(luNewHull < lWorldMap.GetNumTrafficHulls(),
                                     "New hull is out of bounds:" << luNewHull << " max:" << lWorldMap.GetNumTrafficHulls(),
                                     CGS_ARTIST_FILE, 476);
                lpHull = lWorldMap.GetTrafficHullData()[lpPositionInOut->muHullIndex];
            }

            CGS_ASSERT_STREAM_AT(luNewSection < lpHull->muNumSections,
                                 "New section is out of bounds:" << luNewSection << " max:" << lpHull->muNumSections,
                                 CGS_ARTIST_FILE, 481);
            lpSection            = lpHull->GetSection(luNewSection);
            lpaCumulativeLengths = lpHull->GetRungLengthsForSection(luNewSection);
            luNumSegments        = lpSection->GetNumSegments();

            luCurrentRung              = luNumSegments - 1;
            lpPositionInOut->muSection = luNewSection;
            lfParamAlong               = static_cast<f32>(luNumSegments) - 0.0001f;
            CGS_ASSERT_STREAM_AT(luCurrentRung == static_cast<u32>(lfParamAlong),
                                 "Current rung got out of sync(3): r=" << luCurrentRung << ", p=" << lfParamAlong,
                                 CGS_ARTIST_FILE, 491);
        }

        lfSegmentLength = lpaCumulativeLengths[luCurrentRung + 1] - lpaCumulativeLengths[luCurrentRung];
    }

    CGS_ASSERT_AT(lfParamAlong >= 0.0f, "lfParamAlong >= 0.0f", CGS_ARTIST_FILE, 498);
    lpPositionInOut->mfParamAlongSection = lfParamAlong;
    lpPositionInOut->muRung              = static_cast<u8>(lfParamAlong);
}

// ----------------------------------------------------------------------------
// MoveAlongTrafficLane @0x8222BC48 -- the dispatcher, four statements:
//   assert(lpPositionInOut->mbValid)                               (:517)
//   if (lfDistToMove >= 0.0f) MoveAlongTrafficLaneForwards (dir, map,  lfDistToMove, pos, xf);
//   else                      MoveAlongTrafficLaneBackwards(dir, map, -lfDistToMove, pos, xf);
// ----------------------------------------------------------------------------
void TrafficLaneTruck::MoveAlongTrafficLane(BrnTraffic::Directions lePreferredDirection,
                                            const BrnDirector::WorldMap& lrWorldMap,
                                            f32 lfDistToMove,
                                            BrnDirector::WorldMap::LanePosition* lpPositionInOut,
                                            rw::math::vpu::Matrix44Affine* lpTransformOut)
{
    CGS_ASSERT_AT(lpPositionInOut->mbValid, "lpPositionInOut->mbValid", CGS_ARTIST_FILE, 517);

    // ARTIST 0x8222BCB4 takes the forwards path only for an ordered >= comparison.
    if (!(lfDistToMove >= 0.0f))
        MoveAlongTrafficLaneBackwards(lePreferredDirection, lrWorldMap, -lfDistToMove,
                                      lpPositionInOut, lpTransformOut);
    else
        MoveAlongTrafficLaneForwards(lePreferredDirection, lrWorldMap, lfDistToMove,
                                     lpPositionInOut, lpTransformOut);
}

// ----------------------------------------------------------------------------
// ⭐⭐ TrafficLaneTruck::Update @0x82247AC0 -- THE FRAME ADVANCE.
//
// DWARF (BrnBehaviourRoadRunner.cpp:93) gives every local by name; the console body is 245
// instructions and reads statement for statement as:
//
//   assert(mbPrepared)                                             (:95)
//   if (!mLanePosition.mbValid) return;
//   lfDistToMove    = mfSpeed * lfTimestep;                        (:105)
//   lfBlendDistance = (lfDistToMove < 0.0f) ? -mfBlendDistance : mfBlendDistance;   (:107)
//   lLanePositionA = lLanePositionB = mLanePosition;               (:119/:120, 4 QWORD copies each)
//   MoveAlongTrafficLane(E_DIR_LEFT, lWorldMap, lfDistToMove,                    &lLanePositionA, &lTransformA);
//   MoveAlongTrafficLane(E_DIR_LEFT, lWorldMap, lfDistToMove + lfBlendDistance,  &lLanePositionB, &lTransformB);
//   lNewTransform = SLerp(mTransform,                                             (:126)
//                         Utils::CreateLookAt(lTransformA.GetW(), lTransformB.GetW()),
//                         mfTransformBlendAmount, lUnusedAngle);                (:125)
//   if (!rw::math::fpu::IsZero(lfTimestep))
//   {
//       lFramesPerSec   = 1.0f / lfTimestep;                        (:130)
//       mLinearVelocity = (lNewTransform.GetW() - mTransform.GetW()) * lFramesPerSec;
//       lRelative       = Mult(lNewTransform, InverseOfMatrixWithOrthonormal3x3(mTransform));
//       lNewAngularVelocity = EulerAnglesZXYFromMatrix44Affine(lRelative, 0, 0.01f)
//                             * lFramesPerSec;                      (:135)
//       mLocalAngularVelocity = Lerp(mLocalAngularVelocity, lNewAngularVelocity,
//                                    mfTransformBlendAmount * 0.5f);
//   }
//   assert(IsValid(mLocalAngularVelocity))                          (:139)
//   mTransform    = lNewTransform;
//   mLanePosition = lLanePositionA;
//
// ⚠️ ORDERING IS LOAD-BEARING and easy to get wrong from the pseudocode: the slerped frame is
// held in a STACK slot for the whole velocity block and only stored into mTransform at the
// very end (asm 0x82247E4C..0x82247E58), so every `mTransform` read inside the block is the
// PREVIOUS frame's -- which is exactly what makes the velocities finite differences. The two
// direction arguments really are the literal `1` at 0x82247B98 / 0x82247BC0 == E_DIR_LEFT.
// The constants: flt_82001C98 = 1.0f, flt_82001DA0 = 0.5f, flt_82002138 = 0.01f (the Euler
// near-vertical epsilon, matching CameraUtils.h's default), flt_82001770 / flt_82002514 =
// +/-2^-23 (the fpu IsZero pair). All dumped, none guessed.
//
// ⭐ THE ANGULAR HALF IS NOW REAL. Utils::EulerAnglesZXYFromMatrix44Affine @0x82222180 was the
// last gate in this body and it is bodied (CameraUtils.cpp); mLocalAngularVelocity is filled
// every frame, which is what feeds BehaviourRoadRunner::Update's camera BANK.
// ----------------------------------------------------------------------------
void TrafficLaneTruck::Update(const BrnDirector::WorldMap& lWorldMap, f32 lfTimestep,
                              void* /*lpRandom*/)
{
    CGS_ASSERT_AT(mbPrepared, "mbPrepared", CGS_ARTIST_FILE, 95);

    if (mLanePosition.mbValid)
    {
        const f32 lfDistToMove = mfSpeed * lfTimestep;
        f32       lfBlendDistance;
        if (lfDistToMove >= 0.0f)
        {
            lfBlendDistance = mfBlendDistance;
        }
        else
        {
            lfBlendDistance = -mfBlendDistance;
        }

        rw::math::vpu::Matrix44Affine       lTransformA;
        rw::math::vpu::Matrix44Affine       lTransformB;
        BrnDirector::WorldMap::LanePosition lLanePositionA = mLanePosition;
        BrnDirector::WorldMap::LanePosition lLanePositionB = mLanePosition;
        MoveAlongTrafficLane(BrnTraffic::E_DIR_LEFT, lWorldMap, lfDistToMove, &lLanePositionA, &lTransformA);
        MoveAlongTrafficLane(BrnTraffic::E_DIR_LEFT, lWorldMap, lfDistToMove + lfBlendDistance, &lLanePositionB,
                             &lTransformB);

        VecFloat lUnusedAngle;
        const rw::math::vpu::Matrix44Affine lNewTransform =
            rw::math::vpu::SLerp(mTransform, Utils::CreateLookAt(lTransformA.wAxis, lTransformB.wAxis),
                                 mfTransformBlendAmount, lUnusedAngle);

        if (!rw::math::fpu::IsZero(lfTimestep))
        {
            const VecFloat lFramesPerSec = 1.0f / lfTimestep;
            mLinearVelocity = (lNewTransform.wAxis - mTransform.wAxis) * lFramesPerSec;

            const rw::math::vpu::Vector3 lNewAngularVelocity =
                Utils::EulerAnglesZXYFromMatrix44Affine(
                    rw::math::vpu::Mult(lNewTransform, rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(mTransform)),
                    0, 0.01f) * lFramesPerSec;
            mLocalAngularVelocity = rw::math::vpu::Lerp(mLocalAngularVelocity, lNewAngularVelocity,
                                                        VecFloat(mfTransformBlendAmount * 0.5f));
        }

        CGS_ASSERT_AT(rw::math::vpu::IsValid(mLocalAngularVelocity), "IsValid(mLocalAngularVelocity)", CGS_ARTIST_FILE, 139);

        mTransform    = lNewTransform;
        mLanePosition = lLanePositionA;
    }
}

// ----------------------------------------------------------------------------
// TrafficLaneTruck::GetTransform @0x821F53D8
// Asserts the truck is prepared, then copies the 64-byte transform (four 16-byte aligned rows,
// lvx128/stvx128 at base this+0x20, stride 16) into the by-value return slot.
// ----------------------------------------------------------------------------
rw::math::vpu::Matrix44Affine TrafficLaneTruck::GetTransform() const
{
    CGS_ASSERT_AT(mbPrepared,
        "mbPrepared", CGS_ARTIST_BRNBEHAVIOURROADRUNNER_FILE, 63 /* ARTIST 0x821F5408 */);
    return mTransform;                                 // 4x lvx128 (this+0x20) -> 4x stvx128 (sret)
}

// ----------------------------------------------------------------------------
// TrafficLaneTruck::GetLocalAngularVelocity @0x821F5470
// ----------------------------------------------------------------------------
rw::math::vpu::Vector3 TrafficLaneTruck::GetLocalAngularVelocity() const
{
    CGS_ASSERT_AT(mbPrepared,
        "mbPrepared", CGS_ARTIST_BRNBEHAVIOURROADRUNNER_FILE, 73 /* ARTIST 0x821F54A0 */);
    return mLocalAngularVelocity;                      // lvx128 (this+0x60) -> stvx128 (sret)
}

// ----------------------------------------------------------------------------
// TrafficLaneTruck::GetLinearVelocity @0x821F54E0
// ----------------------------------------------------------------------------
rw::math::vpu::Vector3 TrafficLaneTruck::GetLinearVelocity() const
{
    CGS_ASSERT_AT(mbPrepared,
        "mbPrepared", CGS_ARTIST_BRNBEHAVIOURROADRUNNER_FILE, 76 /* ARTIST 0x821F5510 */);
    return mLinearVelocity;                            // lvx128 (this+0x70) -> stvx128 (sret)
}

// ============================================================================
// BehaviourRoadRunner::Construct @0x8222BCE0  -- vtable slot 0, dispatched by
// BehaviourHelper::Prepare the instant the pool hands out a slot.
//
// Every store below is in the asm; the offset each one names is resolved by the layout in the
// header. The first seven (`*(this+4)`, `*(this+8..12)`, `*(this+16)`) are the base's own six
// fields -- i.e. the inlined Behaviour::Construct.
// ============================================================================
void BehaviourRoadRunner::Construct()
{
    Behaviour::Construct();                             // *(this+4)=0, +8..+12=0, +16=0

    mTrafficLaneTruck.Construct();                      // truck +0x80 = 0.0f, +0x8C / +0x1E = false

    mTopLeftBottomRight.Construct();                    // *(this+176) = 0
    mTopRightBottomLeft.Construct();                    // *(this+256) = 0

    mfDirection             = 1.0f;                     // *(this+668)
    mbIsColliding           = false;                    // *(this+692)
    mbWasCollidingLastFrame = false;                    // *(this+693)

    mLineTestFineA.Construct();                         // *(this+336) = 0
    mLineTestFineB.Construct();                         // *(this+344) = 0

    mShake.Construct();                                 // +0x240..+0x24C = 0.0f
    mShakeParams.Construct();                           // +0x25C / +0x258 / +0x250 / +0x254, then re-tuned:
    mShakeParams.mfXYShakeMagnitudeDegs  = 0.0f;        // stfs flt_82001CC0, 0x250
    mShakeParams.mfWobbleCenteringFactor = 0.25f;       // stfs flt_82003F40, 0x25C
    mShakeParams.mfXYWobbleMagnitudeDegs = 1.0f;        // stfs flt_82001C98, 0x258

    mLastShakeTransform.SetIdentity();                  // the four rows at +0x200

    mbOccluded         = false;                         // *(this+701)
    mbFixationsAllowed = false;                         // *(this+700)
    mpParameters       = 0;                             // *(this+20) = 0
}

// ============================================================================
// BehaviourRoadRunner::Prepare @0x8220F748 -- vtable slot 1, dispatched by
// BehaviourManager::PrepareBehaviours once per allocation.
//
// ⭐ IT TOUCHES NOTHING OUTSIDE ITSELF AND ALWAYS RETURNS TRUE. That matters: the road-runner's
// Prepare cannot fail, so BehaviourManager::PrepareBehaviours always clears the "needs
// preparing" bit on the very next pass -- which is precisely what lets
// ArbStateAttractMode::Prepare stop returning false and the attract state leave
// E_STATE_PREPARING. The world-data dependency lives in Update, not here.
//
// Every store is in the asm; the offsets resolve through the header's layout.
// ============================================================================
bool BehaviourRoadRunner::Prepare(const BehaviourSharedPrepareReleaseInfo& /*lrInfo*/)
{
    SetNotPrepared();                              // *(this+8) = 0 -- Update re-seeds the truck

    // The console opens with Utils::TransitionSmoother::Set(&mHeight, ...) at 0x8220F7A4. Its four
    // arguments are the pooled literals the function loads for it: 4.0f (0x82004EF4, f1: the value),
    // 0.0099999998f (0x82002138, f2: the lerp amount), 0.1f (0x82004014, f3: its own lerp amount)
    // and 100.0f (0x820049E0, f4: the similarity tolerance scale).
    mHeight.Set(4.0f, 0.0099999998f, 0.1f, 100.0f);

    // The statements follow the PS3 line table (:594..:617). PS3 :594 also seeds mfDesiredSpeed, which PickNewMode writes again: no store of
    // it is left in ARTIST.
    mfSpeedBlendAmount            = 0.0099999998f; // *(this+664) 0x8220F7B0
    mfCurrentModeTime             = 0.0f;          // *(this+628)
    mfCurrentModeDuration         = 30.0f;         // *(this+632)
    meMode                = E_MODE_COUNT;          // :600
    PickNewMode();                                 // :601

    mfFixationAmount              = 0.0f;          // *(this+608)
    mfFixationBlendTimeReciprocal = 0.125f;        // *(this+612)
    mbHasFixation       = false;                   // *(this+702)
    mbFixationIsValid   = false;                   // *(this+704)
    mbStartingFixation  = false;                   // *(this+703)
    mfFixationStartDistance       = 100.0f;        // *(this+616)
    mfFixationEndDistance         = 120.0f;        // *(this+620)
    mfBankingScale                = 0.15000001f;   // *(this+676)
    mfDesiredBankingScale         = 0.0f;          // *(this+672)
    mfBankingScaleBlendAmount     = 0.1f;          // *(this+680)
    mfTimeSinceLastCollisionStarted = 0.0f;        // *(this+684)
    mfTimeSinceLastCollision        = 0.0f;        // *(this+688)

    return true;                                   // li r3, 1 (unconditional)
}

// ============================================================================
// BehaviourRoadRunner::Reverse (BrnBehaviourRoadRunner.h:331)
//
// Turn the fly-by round. X360: inlined at BrnArbStateCrashNav::Update's ACTIVE_TURNABOUT case
// (asm @0x8226DF7C), where three `fmuls` against flt_820037C8 (== -1.0) negate, IN THIS ORDER,
// the words at +0x29C, +0x294 and +0xA0 -- which this layout resolves to mfDirection, the
// desired speed, and the truck's live speed. The crash-nav state calls it right after clearing
// the prepared gate, so Update re-seeds the lane walking the other way.
// ============================================================================
void BehaviourRoadRunner::Reverse()
{
    mfDirection    = mfDirection    * -1.0f;                           // +0x29C
    mfDesiredSpeed = mfDesiredSpeed * -1.0f;                           // +0x294
    mTrafficLaneTruck.SetSpeed(mTrafficLaneTruck.GetSpeed() * -1.0f);  // +0x0A0 (truck +0x80)
}

// The class statics (DWARF BrnBehaviourRoadRunner.h, private), in ARTIST's .data order.
u32 BehaviourRoadRunner::KU_ROAD_RUNNER_TEST_PROBABILITY  = 2;       // 0x82CDA748 (percent)
u32 BehaviourRoadRunner::KU_LINE_TEST_PROBABILITY         = 10;      // 0x82CDA74C (percent)
f32 BehaviourRoadRunner::KF_PREDICTION_TIME_AHEAD_OF_FADE = 0.5f;    // 0x82CDA750
f32 BehaviourRoadRunner::KF_AVOID_SPEED                   = 60.0f;   // 0x82CDA754
f32 BehaviourRoadRunner::KF_FADE_OUT_TIME                 = 1.0f;    // 0x82CDA758
f32 BehaviourRoadRunner::KF_SAFE_TIME_BEFORE_FADE_IN      = 1.0f;    // 0x82CDA75C
f32 BehaviourRoadRunner::KF_MAX_OCCLUSION_TIME            = 4.0f;    // 0x82CDA760
f32 BehaviourRoadRunner::KF_SHAKE_BLENDING                = 0.03f;   // 0x82CDA764

// ============================================================================
// BehaviourRoadRunner::PickNewMode (DWARF .cpp:1113) -- E_MODE_LOW_SLOW is the only mode below E_MODE_COUNT. ARTIST expands
// both calls in Update (0x82247F28..0x82247F50, 0x82248670..0x8224868C).
// ============================================================================
inline void BehaviourRoadRunner::PickNewMode()
{
    meMode            = E_MODE_LOW_SLOW;
    mfCurrentModeTime = 0.0f;

    mfCurrentModeDuration = 30.0f;                 // 0x82004F5C
    mHeight.SetTarget(4.0f);                       // 0x82004EF4
    mfDesiredSpeed        = mfDirection * 3.0f;    // 0x82004270
    mfDesiredBankingScale = 0.15f;                 // 0x82004E58
}

// ============================================================================
// BehaviourRoadRunner::Update @0x82247E98 (DWARF .cpp:632) -- vtable slot 2. The camera rides the truck along the traffic
// lanes: it speeds up while last frame's two near-clip line tests hit something, banks with the lane's turn, looks towards a
// point of interest while it holds one (the fixation), and shakes.
// ============================================================================
bool BehaviourRoadRunner::Update(Camera& lCamera, const BehaviourSharedInfo& lrSharedInfo)
{
    if (HasFailed())
    {
        return true;
    }

    if (!IsPrepared())
    {
        if (mTrafficLaneTruck.Prepare(*lrSharedInfo.mpWorldMap, lrSharedInfo.mPlayerInfo.mRaceCarState.mTransform.Pos()))
        {
            mTrafficLaneTruck.SetSpeed(0.0f);
            PickNewMode();
            mbHasFixation = false;
            SetPrepared();
        }
        else
        {
            Fail(lCamera, ValidityAccount::E_FAILED_COULDNT_FIND_ROADSIDE);
            return true;
        }
    }

    lCamera.GetState().SetFlag(CameraState::E_FLAG_VALID, true);

    const f32 lfTimestep = lrSharedInfo.GetTimestep().Get(GetTimestepType());

    // The two line tests asked for last frame. A static traffic vehicle does not count.
    bool lbCollided = false;
    if (mTopLeftBottomRight.HasPackage() && mTopRightBottomLeft.HasPackage())
    {
        if (mTopLeftBottomRight.GetPackage().mbIntersection)
        {
            if (mTopLeftBottomRight.GetPackage().mEntityId.GetOwner() != BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE
                || BrnTraffic::GetVehicleSpecies(mTopLeftBottomRight.GetPackage().mEntityId.GetEntityIndex()) == BrnTraffic::Vehicle::E_SPECIES_STATIC)
            {
                lbCollided = true;
            }
        }
        if (mTopRightBottomLeft.GetPackage().mbIntersection)
        {
            if (mTopRightBottomLeft.GetPackage().mEntityId.GetOwner() != BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE
                || BrnTraffic::GetVehicleSpecies(mTopRightBottomLeft.GetPackage().mEntityId.GetEntityIndex()) == BrnTraffic::Vehicle::E_SPECIES_STATIC)
            {
                lbCollided = true;
            }
        }
    }
    mTopLeftBottomRight.Clear();
    mTopRightBottomLeft.Clear();

    mbWasCollidingLastFrame = mbIsColliding;

    if (!mbIsColliding && lbCollided)
    {
        mbIsColliding                   = true;
        mfTimeSinceLastCollisionStarted = 0.0f;
        mfTimeSinceLastCollision        = 0.0f;
    }
    else if (mbIsColliding)
    {
        mfTimeSinceLastCollisionStarted += lfTimestep;
        if (!lbCollided)
        {
            mfTimeSinceLastCollision += lfTimestep;
            if (mfTimeSinceLastCollision > KF_SAFE_TIME_BEFORE_FADE_IN && mfTimeSinceLastCollisionStarted > KF_FADE_OUT_TIME)
            {
                mbIsColliding = false;
            }
        }
        else
        {
            mfTimeSinceLastCollision = 0.0f;
        }
    }

    mfBankingScale += (mfDesiredBankingScale - mfBankingScale) * mfBankingScaleBlendAmount;
    mHeight.Update(lrSharedInfo.GetTimestep().Get(GetTimestepType()));
    if (mbIsColliding && mfTimeSinceLastCollisionStarted > KF_FADE_OUT_TIME)
    {
        mTrafficLaneTruck.SetSpeed(mfDirection * KF_AVOID_SPEED);
    }
    else
    {
        mTrafficLaneTruck.SetSpeed(mfDesiredSpeed);
    }

    mTrafficLaneTruck.Update(*lrSharedInfo.mpWorldMap, lrSharedInfo.GetTimestep().Get(GetTimestepType()), lrSharedInfo.mpRandom);

    lCamera.SetTransform(mTrafficLaneTruck.GetTransform());
    lCamera.ValidateTransformWithDebugInfo();
    lCamera.mTransform.SetW(lCamera.mTransform.GetW() + lCamera.mTransform.GetY() * VecFloat(mHeight.Get())
                            + lCamera.mTransform.GetX() * 2.25f);   // 0x82009A74
    lCamera.SetFOV(95.0f);                                           // 0x8200A030
    lCamera.GetEffects().SetShowBlackBars(true);

    Matrix44Affine lBankingTransform = rw::math::vpu::Matrix44AffineFromZRotationAngle(-mTrafficLaneTruck.GetLocalAngularVelocity().Y() * mfBankingScale);
    lCamera.SetTransform(lBankingTransform * lCamera.GetTransform());
    lCamera.ValidateTransformWithDebugInfo();

    if (mfFixationAmount != 0.0f)
    {
        VecFloat lUnusedAngle;
        lCamera.SetTransform(rw::math::vpu::SLerp(lCamera.GetTransform(), Utils::CreateLookAt(lCamera.GetTransform().Pos(), mFixationPoint),
                                                  Utils::SineLerp(0.0f, 1.0f, mfFixationAmount), lUnusedAngle));
        lCamera.ValidateTransformWithDebugInfo();
    }

    if (mbHasFixation && mbFixationIsValid)
    {
        mfFixationAmount += mfFixationBlendTimeReciprocal * lrSharedInfo.GetTimestep().Get(BrnDirector::Timestep::E_WORLD);
        if (mfFixationAmount > 1.0f)
        {
            mfFixationAmount = 1.0f;
        }
    }
    else
    {
        mfFixationAmount -= mfFixationBlendTimeReciprocal * lrSharedInfo.GetTimestep().Get(BrnDirector::Timestep::E_WORLD);
        if (mfFixationAmount < 0.0f)
        {
            mfFixationAmount = 0.0f;
        }
    }

    if (mbHasFixation)
    {
        if (rw::math::vpu::MagnitudeSquared(lCamera.GetTransform().Pos() - mFixationPoint) >= mfFixationEndDistance * mfFixationEndDistance)
        {
            mbHasFixation = false;
        }
    }

    mfCurrentModeTime += lrSharedInfo.GetTimestep().Get(BrnDirector::Timestep::E_WORLD);
    if (mfCurrentModeTime > mfCurrentModeDuration)
    {
        PickNewMode();
    }

    // The two diagonals of the near clip plane, swept ahead by the distance covered until the fade is over.
    {
        const f32 kfPredictionTime = KF_PREDICTION_TIME_AHEAD_OF_FADE + KF_FADE_OUT_TIME;

        Vector3 lTopLeft;
        Vector3 lTopRight;
        Vector3 lBottomLeft;
        Vector3 lBottomRight;
        Utils::CalcNearClipCorners(lCamera.GetTransform(), lCamera.GetNearClipDistance(), lCamera.GetFOV(), 1.0f / lCamera.GetAspectRatio(),
                                   &lTopLeft, &lTopRight, &lBottomLeft, &lBottomRight);

        if (!rw::math::vpu::IsZero(mTrafficLaneTruck.GetLinearVelocity()))
        {
            const Vector3 lNormalisedVelocity = rw::math::vpu::Normalize(mTrafficLaneTruck.GetLinearVelocity());
            const Vector3 lLookAhead          = lNormalisedVelocity * (mfDesiredSpeed * mfDirection * kfPredictionTime);

            const u32 luEntityFlags = 10;   // the world and the traffic vehicles (li r5, 0xA at 0x822487C8)
            lrSharedInfo.mpSceneQueryInterface->LineTestNearest(mTopLeftBottomRight, luEntityFlags, 0xFFu, lTopLeft, lBottomRight + lLookAhead,
                CgsSceneManager::K_INVALID_ENTITY_ID, CgsSceneManager::SceneManagerIO::E_EXCLUDE_ALL_CHILD_PARTS);
            lrSharedInfo.mpSceneQueryInterface->LineTestNearest(mTopRightBottomLeft, luEntityFlags, 0xFFu, lTopRight, lBottomLeft + lLookAhead,
                CgsSceneManager::K_INVALID_ENTITY_ID, CgsSceneManager::SceneManagerIO::E_EXCLUDE_ALL_CHILD_PARTS);
        }
    }

    lCamera.GetEffects().mMotionBlurData.Set(true, false, 0.0f, 1.0f);
    lCamera.GetState().SetFlag(CameraState::E_FLAG_ROAD_FOLLOWING_CAM, true);

    // Now and then, look for a point of interest ahead of the truck.
    bool           lbCheckForInterestingPointThisFrame = lrSharedInfo.mpRandom->RandomUInt(0, 100) <= KU_ROAD_RUNNER_TEST_PROBABILITY;
    Matrix44Affine lFixationToWorld;
    Vector3        lExtents;
    if (!mbHasFixation && mbFixationsAllowed && lbCheckForInterestingPointThisFrame && mfFixationAmount == 0.0f
        && lrSharedInfo.mpWorldMap->GetInterestingPointNear(lCamera.GetTransform().Pos(), mfFixationStartDistance, &lExtents, &lFixationToWorld))
    {
        const Vector3  lCameraToTargetNormalised = rw::math::vpu::Normalize(lFixationToWorld.Pos() - lCamera.GetTransform().Pos());
        const VecFloat lCosAngle                 = rw::math::vpu::Dot(lCameraToTargetNormalised, mTrafficLaneTruck.GetTransform().ZAxis());
        static f32     sfMinCosAngle             = 0.5f;   // 0x82CDAD80
        if (lCosAngle.GetFloat() > sfMinCosAngle)
        {
            mWorldToFixation = rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(lFixationToWorld)
                             * rw::math::vpu::Matrix44AffineFromScale(CgsNumeric::NewtonRaphsonReciprocal(lExtents * rw::math::vpu::GetVecFloat_Half()));
            mFixationPoint            = lFixationToWorld.Pos();
            mDebugFixationTransform   = lFixationToWorld;
            mDebugFixationHalfExtents = lExtents * rw::math::vpu::GetVecFloat_Half();
            mbHasFixation          = true;
            mfFixationOccludedTime = 0.0f;
            mbStartingFixation     = true;
            mbFixationIsValid      = true;
        }
    }

    // The fixation's visibility, both ways along the line; PostCollisionUpdate reads the results.
    bool lbProbablyDoTests = lrSharedInfo.mpRandom->RandomUInt(0, 100) <= KU_LINE_TEST_PROBABILITY;
    if ((mbHasFixation && mbFixationIsValid && lbProbablyDoTests) || (mbHasFixation && mbStartingFixation))
    {
        lrSharedInfo.mpSceneQueryInterface->LineTestFine(mLineTestFineA, 0x1E, 0xFFu, lCamera.GetTransform().Pos(), mFixationPoint,
            lrSharedInfo.mPlayerInfo.mRaceCarState.mEntityId, CgsSceneManager::SceneManagerIO::E_EXCLUDE_ALL_CHILD_PARTS);
        lrSharedInfo.mpSceneQueryInterface->LineTestFine(mLineTestFineB, 0x1E, 0xFFu, mFixationPoint, lCamera.GetTransform().Pos(),
            lrSharedInfo.mPlayerInfo.mRaceCarState.mEntityId, CgsSceneManager::SceneManagerIO::E_EXCLUDE_ALL_CHILD_PARTS);
    }

    Matrix44Affine lNewShakeTransform = rw::math::vpu::GetMatrix44Affine_Identity();
    mShake.Update(lNewShakeTransform, mShakeParams, *lrSharedInfo.mpRandom, lfTimestep, 1.0f);
    VecFloat lUnused;
    mLastShakeTransform = rw::math::vpu::SLerp(mLastShakeTransform, lNewShakeTransform, KF_SHAKE_BLENDING, lUnused);

    const Matrix44Affine lShakenCamera = mLastShakeTransform * lCamera.GetTransform();
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lShakenCamera), "IsValid(lShakenCamera)", CGS_ARTIST_FILE, 896);
    lCamera.SetTransform(lShakenCamera);
    lCamera.ValidateTransformWithDebugInfo();

    return true;
}

// ============================================================================
// BehaviourRoadRunner::PostCollisionUpdate @0x8220F850 -- vtable slot 3. Reads the two fine line tests: a hit on a
// surface other than the invisible one (0x820A37DF) and outside the fixation's unit box occludes the fixation. An
// occluded fixation is dropped at once while it starts, or after KF_MAX_OCCLUSION_TIME.
// ============================================================================
bool BehaviourRoadRunner::PostCollisionUpdate(Camera& /*lrCamera*/, const BehaviourSharedInfo& lrSharedInfo)
{
    bool lbOccludedThisFrame = false;   // DWARF :914

    if (mLineTestFineA.HasPackage() && mLineTestFineA.GetPackage()->GetNumIntersections() > 0)
    {
        const CgsSceneManager::SceneManagerIO::OutEventLineTestFineResult& lResult = *mLineTestFineA.GetPackage();   // DWARF :925
        for (s32 liLoop = 0; liLoop < lResult.GetNumIntersections(); ++liLoop)
        {
            BrnWorld::CollisionTag lTag;
            lTag.Construct(lResult.GetIntersection(liLoop).mu16MaterialTag, lResult.GetIntersection(liLoop).mu16GroupTag);
            if (lTag.GetSurfaceId() != BrnWorld::KU8_COLLISION_INVISIBLE_SURFACE_ID)
            {
                const rw::math::vpu::Vector3 lPoint = lResult.GetIntersection(liLoop).mPosition;
                const rw::math::vpu::Vector3 lPointInFixationSpace = rw::math::vpu::TransformPoint(lPoint, mWorldToFixation);
                const bool lbPointInBoundingBox = rw::math::vpu::CompAllTrue(rw::math::vpu::CompLessEqual(
                    rw::math::vpu::Abs(lPointInFixationSpace), rw::math::vpu::GetVector3_One())).GetBool();
                if (!lbPointInBoundingBox)
                {
                    lbOccludedThisFrame = true;
                }
            }
        }
    }

    if (mLineTestFineB.HasPackage() && mLineTestFineB.GetPackage()->GetNumIntersections() > 0)
    {
        const CgsSceneManager::SceneManagerIO::OutEventLineTestFineResult& lResult = *mLineTestFineB.GetPackage();   // DWARF :996
        for (s32 liLoop = 0; liLoop < lResult.GetNumIntersections(); ++liLoop)
        {
            BrnWorld::CollisionTag lTag;
            lTag.Construct(lResult.GetIntersection(liLoop).mu16MaterialTag, lResult.GetIntersection(liLoop).mu16GroupTag);
            if (lTag.GetSurfaceId() != BrnWorld::KU8_COLLISION_INVISIBLE_SURFACE_ID)
            {
                const rw::math::vpu::Vector3 lPoint = lResult.GetIntersection(liLoop).mPosition;
                const rw::math::vpu::Vector3 lPointInFixationSpace = rw::math::vpu::TransformPoint(lPoint, mWorldToFixation);
                const bool lbPointInBoundingBox = rw::math::vpu::CompAllTrue(rw::math::vpu::CompLessEqual(
                    rw::math::vpu::Abs(lPointInFixationSpace), rw::math::vpu::GetVector3_One())).GetBool();
                if (!lbPointInBoundingBox)
                {
                    lbOccludedThisFrame = true;
                }
            }
        }
    }

    if (mLineTestFineA.HasPackage() && mLineTestFineB.HasPackage())
    {
        mbOccluded = lbOccludedThisFrame;
    }

    if (mbOccluded)
    {
        if (mbStartingFixation)
        {
            mbFixationIsValid = false;
        }

        mfFixationOccludedTime += lrSharedInfo.GetTimestep().Get(GetTimestepType());
        if (mfFixationOccludedTime > KF_MAX_OCCLUSION_TIME && lbOccludedThisFrame)
        {
            mbFixationIsValid = false;
        }
    }
    else
    {
        mfFixationOccludedTime = 0.0f;
    }

    mbStartingFixation = false;
    mLineTestFineA.Clear();
    mLineTestFineB.Clear();
    return true;
}

// ============================================================================
// GetName @0x821FB130 -- a single `lis/addi` of the literal, then blr.
// ============================================================================
const char* BehaviourRoadRunner::GetName() const
{
    return "BehaviourRoadRunner";
}

// ============================================================================
// GetParameters / SetParameters (BrnBehaviourRoadRunner.cpp:1172 / :1185 + the typed :312
// setter). The typed setter is the one the arbitrator states call; the virtual pair is how the
// generic (attribute-driven) NewBehaviour overload reaches it.
// ============================================================================
const Behaviour::Parameters* BehaviourRoadRunner::GetParameters() const
{
    return mpParameters;
}

void BehaviourRoadRunner::SetParameters(const Behaviour::Parameters* lpParameters)
{
    CGS_ASSERT_AT(lpParameters->GetType() == eBehaviourRoadRunner,
                  "lpParameters->GetType() == eBehaviourRoadRunner", CGS_ARTIST_FILE, 1187 /* ARTIST 0x821FB0F8 */);
    mpParameters = static_cast<const Parameters*>(lpParameters);
}

// ARTIST 0x821F5550: the tag assert (BrnBehaviourRoadRunner.h:314, the header inline) and the
// one store; this setter does not touch the prepared flag or the debug name.
void BehaviourRoadRunner::SetParameters(const Parameters* lpParameters)
{
    CGS_ASSERT_AT(lpParameters->GetType() == eBehaviourRoadRunner,
               "lpParameters->GetType() == eBehaviourRoadRunner",
               CGS_ARTIST_BRNBEHAVIOURROADRUNNER_FILE, 314);
    mpParameters = lpParameters;
}

// ============================================================================
// SetupTweaker (BrnBehaviourRoadRunner.cpp:1200) -- hand this behaviour's editable parameters
// to the dev-tools tweaker.
// ⚠️ QUIET GATE: Utils::Tweaker's authoring surface (the AxisMapping tables) is homed but this
// behaviour's per-parameter registration call list is not recovered, and nothing on the live
// path attaches a tweaker (mbTweakerAttached is only ever raised by the manager's AttachTweaker,
// which no committed caller reaches). Marking the base flag is the one observable effect.
// DELETE-WHEN: the tweaker registration call list is read off the console body.
// ============================================================================
void BehaviourRoadRunner::SetupTweaker(Utils::Tweaker& /*lrTweaker*/)
{
    SetTweakerAttached(true);
}

// ============================================================================
// Parameters::Construct (BrnBehaviourRoadRunner.h:300) -- the base parameter head plus this
// behaviour's own type tag, 16 (the camera parameter bank's inlined copy stores it, and the
// bank's serialiser dispatch routes tag 16 to this block type).
// ============================================================================
void BehaviourRoadRunner::Parameters::Construct()
{
    Behaviour::Parameters::Construct();
    mType = 16u;
}

} // namespace Camera
} // namespace BrnDirector

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNBEHAVIOURROADRUNNER_FILE
