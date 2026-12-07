// BrnDirectorWorldMap.cpp -- BrnDirector::WorldMap query bodies.
//   GetLanePositionNearestPoint                 @ 0x8221CE98
//   GetLanePositionNearestPointWithDisplacement @ 0x8221D078
//   GetInterestingPointNear                     @ 0x8221D2A0
//   WalkLaneLeft                                @ 0x821F7800
//   GetTrafficData                              @ 0x82219128
//   GetSafePositionNearest                      @ 0x8223B750
//   GetSafePositionNearestPointWithDisplacement @ 0x8223BA78
//
// Store-for-store to the X360 VMX128 bodies. The closeness/direction predicates are the
// broadcast-lane vcmpgtfp / vmsum3fp results, reproduced as scalar tests over the committed
// rw::math::vpu MagnitudeSquared / Dot helpers. The mpTrafficData.operator->() calls (PVS
// lookup, then hull-array read) are preserved as separate dereferences, matching the asm.
// The X360 CalcTransformAtParameter (the unnamed sub_82219030, asserting at
// BrnTrafficSection.h:675) is the LaneRung* overload -- it computes position + direction + up.
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Utils/BrnDirectorWorldMap.cpp"
#include "GameSource/Director/Utils/BrnDirectorWorldMap.h"
#define CGS_ARTIST_FILE_BRNTRAFFICHULL "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\traffic\\BrnTrafficHull.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"    // CgsDev::Log (diagnostics)
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueue.h"  // RequestInterface<512> (LoadData)
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueueImpl.h"  // RequestInterface<N>::AcquireResource (header-inline; ARTIST inlines it into LoadData)
#include "GameSource/Resource/SharedIO/BrnGameDataEvents.h"        // GetGameDataEvent (the lane replies)
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h" // AcquireResourceResponse
#include "SharedClasses/Traffic/BrnTrafficDataResourceType.h"   // BrnTraffic::TrafficData (mpPvs, GetHull)
#include "SharedClasses/Traffic/BrnTrafficPvs.h"                // BrnTraffic::Pvs::GetHullIndexForPoint
// BrnTrafficSection.h MUST precede BrnTrafficHull.h: it sets BRNTRAFFIC_SECTION_DEFINED so the
// real 48-byte Section (with GetNumSegments/CalcPositionAtParameter) wins over Hull.h's placeholder.
#include "SharedClasses/Traffic/BrnTrafficSection.h"            // BrnTraffic::Section, Neighbour, Side
#include "SharedClasses/Traffic/BrnTrafficHull.h"               // BrnTraffic::Hull (GetSection, mpaRungs)
#include "SharedClasses/Trigger/BrnTriggerData.h"               // BrnTrigger::TriggerData (GetGenericRegion*)
#include "SharedClasses/Trigger/BrnGenericRegion.h"             // BrnTrigger::GenericRegion (+ TriggerRegion/BoxRegion)
#include "rw/math/vpu/vector3_operation.h"                      // operator-, operator*, Dot, MagnitudeSquared
#include "SDKs/EATech/include/rw/math/vpu/constants.h"           // GetVecFloat_Zero

namespace BrnDirector
{
    // Rung step (the X360 walks luRung as a u8 byte counter += 10 each iteration, and
    // the VMX lfParam accumulator += a broadcast 10.0f = unk_82FAAB20).
    static const u8       KU_RUNG_DISTANCE  = 10;
    static const VecFloat KVF_RUNG_DISTANCE(10.0f);

    // LoadData's request constants (the X360 `li r31,1` / `li r10,5` pair at every stage).
    // The event id doubles as the reply's expected miEventId in stages 3 and 5.
    static const s32      KI_DATA_ACQUIRE_REQUEST = 1;
    static const s32      KI_LANE_DATA_POOL_ID    = 5;

    // -------------------------------------------------------------------------
    // Construct -- INLINED by the X360 into DirectorModule::Construct @0x8225C590
    // (see the header for the four attested stores). Bring up the receiver queue every
    // request/response rides and park the state machine at its first stage.
    // -------------------------------------------------------------------------
    void WorldMap::Construct()
    {
        mReceiverQueue.Construct();
        meLoadingState = E_LOADING_STATE_TRIGGERS_NOT_REQUESTED;
    }

    // -------------------------------------------------------------------------
    // LoadData @0x8225F5A0: the seven-state staged load DirectorModule::Prepare pumps until it returns true.
    // DWARF BrnDirectorWorldMap.cpp:66; the locals of its blocks are lpEvent / lpAcquire / liEventSize /
    // lResourceHandle (:85..:88, the trigger reply), lpEvent / liEventSize / liEventType / lpAcquire (:126..:133, the
    // traffic reply) and lpEvent / lpAIDataResponse / liEventSize (:166..:168, the AI reply). Every request rides the
    // map's own mReceiverQueue (+0x60); the three ResourcePtrs sit at +0x00 (traffic), +0x20 (triggers), +0x40 (AI).
    //   0 TRIGGERS_NOT_REQUESTED : AcquireResource(&mReceiverQueue, 1, 5, "TriggerData") (header-inline, no symbol of
    //                              its own in ARTIST) -> LOADING_TRIGGERS, return false
    //   1 LOADING_TRIGGERS       : empty -> false; bind every queued reply's handle to mpTriggerData, Clear ->
    //                              TRAFFIC_NOT_REQUESTED, fall through
    //   2 TRAFFIC_NOT_REQUESTED  : LoadTrafficLanes(&mReceiverQueue, 1, 5) -> LOADING_TRAFFIC, fall through
    //   3 LOADING_TRAFFIC        : length != 1 -> false (more than one reply asserts); bind mpTrafficData from the
    //                              single reply, store LOADED (ARTIST stores 6 here, 0x8225F7A4, and the next arm
    //                              overwrites it), Clear, fall through
    //   4 AI_DATA_ACQUIRE_NOT_STARTED : Clear; GetAILanes(&mReceiverQueue, 1, 5) -> AI_DATA_ACQUIRE_REQUESTED, and
    //                              fall through (no return between 0x8225F7D0 and the queue test)
    //   5 AI_DATA_ACQUIRE_REQUESTED   : empty -> false; bind mpAISectionData from the reply, LOADED, fall through
    //   6 LOADED                 : return true (ARTIST's table entry for 6 is the `li r3,1` after arm 5's state store)
    // The out-locals of the inlined GetFirstEvent take no zero stores on the empty path in ARTIST (0x8225F668 `ble`
    // straight to the loop exit): GetNextEvent is a header-inline member (CgsBaseEventReceiverQueue.h), so the
    // compiler sees it only writes through its out-parameters.
    // -------------------------------------------------------------------------
    bool WorldMap::LoadData(BrnResource::GameDataIO::RequestInterface<512>* lpResourceRequestInterface)
    {
        switch (meLoadingState)
        {
        case E_LOADING_STATE_TRIGGERS_NOT_REQUESTED:
            lpResourceRequestInterface->AcquireResource(&mReceiverQueue, KI_DATA_ACQUIRE_REQUEST,
                                                        KI_LANE_DATA_POOL_ID, "TriggerData");
            meLoadingState = E_LOADING_STATE_LOADING_TRIGGERS;
            return false;

        case E_LOADING_STATE_LOADING_TRIGGERS:
        {
            if (mReceiverQueue.GetLength() == 0)
                return false;

            const CgsModule::Event*                             lpEvent;
            const CgsResource::Events::AcquireResourceResponse* lpAcquire;
            s32                                                 liEventSize;
            CgsResource::ResourceHandle                         lResourceHandle;

            mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            while (lpEvent != 0)
            {
                lpAcquire = reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);
                CGS_ASSERT_AT(lpAcquire != 0, "lpAcquire", CGS_ARTIST_FILE, 95);

                lResourceHandle = lpAcquire->GetHandle();
                mpTriggerData   = lResourceHandle;

                mReceiverQueue.GetNextEvent(reinterpret_cast<const CgsModule::Event*>(lpAcquire), &lpEvent, &liEventSize);
            }
            mReceiverQueue.Clear();
            meLoadingState = E_LOADING_STATE_TRAFFIC_NOT_REQUESTED;
        }
        // fall through: the console drops straight into the traffic request on the same tick.

        case E_LOADING_STATE_TRAFFIC_NOT_REQUESTED:
            lpResourceRequestInterface->LoadTrafficLanes(&mReceiverQueue, KI_DATA_ACQUIRE_REQUEST,
                                                         KI_LANE_DATA_POOL_ID);
            meLoadingState = E_LOADING_STATE_LOADING_TRAFFIC;
        // fall through (the console runs the length test of the next state straight away).

        case E_LOADING_STATE_LOADING_TRAFFIC:
            if (mReceiverQueue.GetLength() == 1)
            {
                const CgsModule::Event*                                       lpEvent;
                s32                                                           liEventSize;
                s32                                                           liEventType;
                const BrnResource::GameDataIO::GetTrafficLaneDataResponse*    lpAcquire;

                liEventType = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
                CGS_ASSERT_AT(liEventType == BrnResource::GameDataIO::EVENT_GET_TRAFFIC_LANES,
                              "WorldMap::LoadData has received a resource with an ID that wasn't requested",
                              CGS_ARTIST_FILE, 131);

                lpAcquire = reinterpret_cast<const BrnResource::GameDataIO::GetTrafficLaneDataResponse*>(lpEvent);
                CGS_ASSERT_AT(lpAcquire->GetEventId() == KI_DATA_ACQUIRE_REQUEST,
                              "lpAcquire->GetEventId() == KI_DATA_ACQUIRE_REQUEST", CGS_ARTIST_FILE, 135);

                mpTrafficData = lpAcquire->GetTrafficLaneHandle();
                meLoadingState = E_LOADING_STATE_LOADED;
                mReceiverQueue.Clear();
            }
            else
            {
                if (mReceiverQueue.GetLength() < 1)
                    return false;

                CGS_FAIL_AT("mReceiverQueue.GetLength() < 1", CGS_ARTIST_FILE, 144);
                return false;
            }
        // fall through.

        case E_AI_DATA_ACQUIRE_NOT_STARTED:
            mReceiverQueue.Clear();
            lpResourceRequestInterface->GetAILanes(&mReceiverQueue, KI_DATA_ACQUIRE_REQUEST,
                                                   KI_LANE_DATA_POOL_ID);
            meLoadingState = E_AI_DATA_ACQUIRE_REQUESTED;
        // fall through (the console runs the queue test of the next state straight away).

        case E_AI_DATA_ACQUIRE_REQUESTED:
        {
            if (mReceiverQueue.GetLength() == 0)
                return false;

            const CgsModule::Event*                             lpEvent;
            const BrnResource::GameDataIO::GetAIDataResponse*   lpAIDataResponse;
            s32                                                 liEventSize;

            mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            CGS_ASSERT_AT(lpEvent != 0, "lpEvent != NULL", CGS_ARTIST_FILE, 172);

            lpAIDataResponse = reinterpret_cast<const BrnResource::GameDataIO::GetAIDataResponse*>(lpEvent);
            CGS_ASSERT_AT(lpAIDataResponse->GetEventId() == 1, "lpAIDataResponse->GetEventId() == 1",
                          CGS_ARTIST_FILE, 176);

            mpAISectionData = lpAIDataResponse->GetAIDataHandle();
            meLoadingState = E_LOADING_STATE_LOADED;
        }
        // fall through: ARTIST's jump-table entry for LOADED is the `li r3,1` right after this arm's state store
        // (0x8225F858), one shared tail.

        case E_LOADING_STATE_LOADED:
            return true;

        default:
            CGS_FAIL_AT("unhandled case", CGS_ARTIST_FILE, 190);
            return false;
        }
    }

    // BrnDirectorWorldMap.h:82 / body @0x8221CE98.
    // Sample the lane rungs of the traffic hull containing lPosition and return the rung
    // point closest to lPosition in squared distance (no direction bias -- the plain sibling
    // of GetLanePositionNearestPointWithDisplacement). Sections are sub-sampled with a stride
    // of max(numSections/50, 1); rungs are stepped KU_RUNG_DISTANCE at a time.
    WorldMap::LanePosition WorldMap::GetLanePositionNearestPoint(Vector3 lPosition) const
    {
        LanePosition lNearest;
        lNearest.mfSquaredDistance = 100000.0f;   // stfs 0x10 (flt_820080E8)
        lNearest.mbValid           = false;       // stb  0x1E

        // hullIndex = pvs->GetHullIndexForPoint(lPosition); pvs == trafficData->mpPvs (+8).
        lNearest.muHullIndex = reinterpret_cast<const BrnTraffic::Pvs*>(
            mpTrafficData.operator->()->mpPvs)->GetHullIndexForPoint(lPosition);

        // DWARF BrnDirectorWorldMap.cpp:359 lpHull, :362 lProspectivePosition and :363 luSection are function-scope
        // locals; TrafficData has no hull accessor (ARTIST reads mpapHulls[index] inline, after the operator-> call).
        const BrnTraffic::Hull* lpHull =
            mpTrafficData.operator->()->mpapHulls[lNearest.muHullIndex];

        Vector3 lProspectivePosition;
        u8      luSection;

        // DWARF's call list ends the loop body with rw::math::vpu::Max<int32_t>: ARTIST divides the u8 section count
        // as a signed int (divw) and keeps it only above 1; the `li r25,0` before the first test is the for-init.
        for (luSection = 0; luSection < lpHull->muNumSections;
             luSection = static_cast<u8>(luSection + rw::math::vpu::Max<s32>(lpHull->muNumSections / 50, 1)))
        {
            const BrnTraffic::Section* lpSection = lpHull->GetSection(luSection);

            u8  luRung;
            f32 lfSquaredDistance;
            for (luRung = 0; luRung < lpSection->GetNumSegments(); luRung = static_cast<u8>(luRung + KU_RUNG_DISTANCE))
            {
                // The X360 broadcasts (float)luRung into the parameter lane each iteration.
                const f32      lfParam = static_cast<f32>(luRung);
                const VecFloat lParam(lfParam);

                lpSection->CalcPositionAtParameter(lpHull->mpaRungs, lParam, luRung, lProspectivePosition);

                lfSquaredDistance = rw::math::vpu::MagnitudeSquared(lPosition - lProspectivePosition);

                if (lfSquaredDistance < lNearest.mfSquaredDistance)
                {
                    lNearest.mfSquaredDistance   = lfSquaredDistance;
                    lNearest.muSection           = luSection;
                    lNearest.mfParamAlongSection = lfParam;
                    lNearest.muRung              = luRung;
                    lNearest.mPosition           = lProspectivePosition;
                    lNearest.mbValid             = true;
                }
            }
        }

        return lNearest;
    }

    // BrnDirectorWorldMap.h:87 / body @0x8221D078.
    // Sample the lane rungs of the traffic hull containing lPosition and return the
    // rung point that is (a) closest to lPosition in squared distance and (b) ahead
    // of lPosition in the lDisplacement direction (Dot(lDisplacement, point-lPosition)
    // > 0). Sections are sub-sampled with a stride of max(numSections/50, 1); rungs
    // are stepped KU_RUNG_DISTANCE at a time.
    WorldMap::LanePosition WorldMap::GetLanePositionNearestPointWithDisplacement(
        Vector3 lPosition, Vector3 lDisplacement) const
    {
        LanePosition lNearest;
        lNearest.mfSquaredDistance = 100000.0f;   // stfs 0x10
        lNearest.mbValid           = false;       // stb  0x1E

        // hullIndex = pvs->GetHullIndexForPoint(lPosition); pvs == trafficData->mpPvs (+8).
        lNearest.muHullIndex = reinterpret_cast<const BrnTraffic::Pvs*>(
            mpTrafficData.operator->()->mpPvs)->GetHullIndexForPoint(lPosition);

        // DWARF BrnDirectorWorldMap.cpp:405 lpHull, :408 lProspectivePosition, :409 luSection, :410 lRung and
        // :411 lNearestDistance are function-scope locals; the distances are VecFloats, so the closeness and
        // direction tests are the rwmath VecFloat compares (ARTIST vcmpgtfp. + mfocrf, 0x8221D1E0 / 0x8221D200).
        const BrnTraffic::Hull* lpHull =
            mpTrafficData.operator->()->mpapHulls[lNearest.muHullIndex];

        Vector3  lProspectivePosition;
        u8       luSection;
        VecFloat lRung;
        VecFloat lNearestDistance(lNearest.mfSquaredDistance);

        for (luSection = 0; luSection < lpHull->muNumSections;
             luSection = static_cast<u8>(luSection + rw::math::vpu::Max<s32>(lpHull->muNumSections / 50, 1)))
        {
            const BrnTraffic::Section* lpSection = lpHull->GetSection(luSection);

            lRung = rw::math::vpu::GetVecFloat_Zero();

            u8       luRung;
            VecFloat lSqDistance;
            for (luRung = 0; luRung < lpSection->GetNumSegments(); luRung = static_cast<u8>(luRung + KU_RUNG_DISTANCE))
            {
                lpSection->CalcPositionAtParameter(lpHull->mpaRungs, lRung, luRung, lProspectivePosition);

                lSqDistance = rw::math::vpu::MagnitudeSquared(lPosition - lProspectivePosition);

                if (lSqDistance < lNearestDistance)
                {
                    if (rw::math::vpu::Dot(lDisplacement, lProspectivePosition - lPosition) >
                        rw::math::vpu::GetVecFloat_Zero())
                    {
                        lNearestDistance             = lSqDistance;
                        lNearest.mPosition           = lProspectivePosition;
                        lNearest.muSection           = luSection;
                        lNearest.muRung              = luRung;
                        lNearest.mbValid             = true;
                        lNearest.mfParamAlongSection = static_cast<f32>(luRung);
                    }
                }

                lRung += KVF_RUNG_DISTANCE;
            }
        }

        lNearest.mfSquaredDistance = lNearestDistance;
        return lNearest;
    }

    // BrnDirectorWorldMap.h:90 / body @0x82219128.
    // Assert the world map has finished loading, then hand back the main-memory
    // TrafficData resource. mpTrafficData is the first member, so GetMemoryResource
    // is called on `this`+0 in the X360.
    const BrnTraffic::TrafficData* WorldMap::GetTrafficData() const
    {
        CGS_ASSERT_AT(meLoadingState == E_LOADING_STATE_LOADED,
                   "meLoadingState == E_LOADING_STATE_LOADED", "..\\..\\..\\GameSource\\Director/Utils/BrnDirectorWorldMap.h", 90);
        return mpTrafficData.GetMemoryResource();
    }

    // BrnDirectorWorldMap.h -- the two hull-array queries the lane walkers use. Both take the
    // same LOADED assert the console re-emits at each inlined site (asm 0x8222AC50 fires it at
    // BrnDirectorWorldMap.h:96 for the count query and :93 for the hull fetch).
    const BrnTraffic::Hull* WorldMap::GetTrafficHullData(u32 luHull) const
    {
        CGS_ASSERT(meLoadingState == E_LOADING_STATE_LOADED,
                   "meLoadingState == E_LOADING_STATE_LOADED");
        return mpTrafficData.GetMemoryResource()->GetHull(luHull);
    }

    u32 WorldMap::GetNumTrafficHulls() const
    {
        CGS_ASSERT(meLoadingState == E_LOADING_STATE_LOADED,
                   "meLoadingState == E_LOADING_STATE_LOADED");
        return mpTrafficData.GetMemoryResource()->muNumHulls;
    }

    // BrnDirectorWorldMap.h:121 / body @0x821F7800.
    // Follow left-lane neighbours across hull-section joins. Each hop rewrites the current
    // (section, rung, parameter) into the neighbour section's frame -- new = theirStartRung +
    // (old - ourStartRung) -- and stops when the section has no further left neighbour for the
    // current rung (FindNeighbourForRung returns 0xFFFF).
    void WorldMap::WalkLaneLeft(const BrnTraffic::Hull* lpHull, u8* lpu8Section,
                                u8* lpu8Rung, f32* lpfParameterOnSection) const
    {
        // DWARF BrnDirectorWorldMap.cpp:486 / :487 / :488: lpSection, luNeighbour and lpNeighbour are the function's
        // locals, and the call list is GetSection, GetNeighbour, GetSection: the two neighbour asserts (BrnTrafficHull.h
        // :247 / :248) belong to Hull::GetNeighbour, which ARTIST inlines here.
        const BrnTraffic::Section*   lpSection = lpHull->GetSection(*lpu8Section);
        u32                          luNeighbour;
        const BrnTraffic::Neighbour* lpNeighbour;

        for (;;)
        {
            // fctidz: the rung index is the parameter truncated toward zero.
            luNeighbour = lpSection->FindNeighbourForRung(
                static_cast<u32>(*lpfParameterOnSection), BrnTraffic::E_LEFT, lpHull);
            if (luNeighbour == 0xFFFFu)
                break;

            lpNeighbour = lpHull->GetNeighbour(luNeighbour);

            // Cross into the neighbour section (GetSection asserts luIndex < muNumSections).
            *lpu8Section = lpNeighbour->muSection;
            lpSection    = lpHull->GetSection(*lpu8Section);

            // Rung, in the neighbour's frame (two stores, matching the two stb in the asm).
            *lpu8Rung = static_cast<u8>(*lpu8Rung - lpNeighbour->muOurStartRung);
            *lpu8Rung = static_cast<u8>(lpNeighbour->muTheirStartRung + *lpu8Rung);
            CGS_ASSERT_AT(*lpu8Rung <= lpSection->muNumRungs,
                       "*lpu8Rung <= lpSection->muNumRungs", CGS_ARTIST_FILE, 500);

            // Parameter, likewise (two stfs).
            *lpfParameterOnSection = *lpfParameterOnSection
                                   - static_cast<f32>(lpNeighbour->muOurStartRung);
            *lpfParameterOnSection = static_cast<f32>(lpNeighbour->muTheirStartRung)
                                   + *lpfParameterOnSection;
            CGS_ASSERT_AT(*lpfParameterOnSection <= static_cast<f32>(lpSection->muNumRungs),
                       "*lpfParameterOnSection <= (float32_t)lpSection->muNumRungs", CGS_ARTIST_FILE, 504);
        }
    }

    // BrnDirectorWorldMap.h:109 / body @0x8221D2A0.
    // Scan the trigger data's generic regions for a Picture-Paradise region (type 18) whose
    // box centre is within lfRadius of lNearTo. On the first hit, write the region box's
    // dimensions to lpExtentsOut and its world transform to lpTransformOut, and return true.
    bool WorldMap::GetInterestingPointNear(Vector3 lNearTo, f32 lfRadius,
                                           Vector3* lpExtentsOut,
                                           Matrix44Affine* lpTransformOut) const
    {
        CGS_ASSERT_AT(lpExtentsOut  != 0, "lpExtentsOut != NULL", CGS_ARTIST_FILE, 451);
        CGS_ASSERT_AT(lpTransformOut != 0, "lpTransformOut != NULL", CGS_ARTIST_FILE, 452);

        const s32 liGenericRegionCount =
            mpTriggerData.operator->()->GetGenericRegionCount();
        const VecFloat lSquaredRadius(lfRadius * lfRadius);   // DWARF :456; fmuls f0,f31,f31 then the lvlx / vspltw broadcast into v127

        for (s32 liLoop = 0; liLoop < liGenericRegionCount; ++liLoop)
        {
            const BrnTrigger::GenericRegion* lpRegion =
                mpTriggerData.operator->()->GetGenericRegion(liLoop);
            if (lpRegion->GetType() != BrnTrigger::GenericRegion::E_TYPE_PICTURE_PARADISE)
                continue;

            const Vector3 lPosition = mpTriggerData.operator->()->GetGenericRegion(liLoop)
                                          ->GetBoxRegion()->GetPosition();
            if (rw::math::vpu::MagnitudeSquared(lPosition - lNearTo) <= lSquaredRadius)
            {
                *lpExtentsOut = mpTriggerData.operator->()->GetGenericRegion(liLoop)
                                    ->GetBoxRegion()->GetDimensions();
                *lpTransformOut = mpTriggerData.operator->()->GetGenericRegion(liLoop)
                                      ->GetBoxRegion()->ComputeTransform();
                return true;
            }
        }

        return false;
    }

    // BrnDirectorWorldMap.h:61 / body @0x8223B750.
    // Nearest safe camera position to lPosition. Find the lane rung nearest lPosition, then
    // walk that section forward or backward (depending on which way the lane tangent points
    // relative to lPosition) to the rung whose lane frame straddles lPosition, cross to the
    // leftmost lane, and drop the result KF_SAFE_POSITION_DROP below the lane along lRight.
    // DWARF BrnDirectorWorldMap.cpp:203: lNearest (:210) and lpHull (:213) at function scope, then lDirection (:219),
    // lRight (:220), lpSection (:221) and lfDistance (:225) in the block of a valid rung. ARTIST copies the
    // returned LanePosition into lNearest (ld / std x4 at 0x8223B7C0..0x8223B7DC): the declaration and the
    // assignment are separate statements.
    bool WorldMap::GetSafePositionNearest(Vector3 lPosition, Vector3& lOut) const
    {
        CGS_ASSERT_AT(meLoadingState == E_LOADING_STATE_LOADED,
                   "meLoadingState == E_LOADING_STATE_LOADED", CGS_ARTIST_FILE, 205);

        lOut = lPosition;   // stvx128 v127 -> lOut (initial store, overwritten below)

        LanePosition lNearest;
        lNearest = GetLanePositionNearestPoint(lPosition);
        const BrnTraffic::Hull* lpHull =
            mpTrafficData.operator->()->mpapHulls[lNearest.muHullIndex];

        Vector3 lResult;

        if (lNearest.mbValid)
        {
            Vector3 lDirection;
            Vector3 lRight = rw::math::vpu::GetVector3_Zero();
            const BrnTraffic::Section* lpSection = lpHull->GetSection(lNearest.muSection);
            f32 lfDistance;

            const VecFloat lParam0(lNearest.mfParamAlongSection);
            lpSection->CalcDirectionAtParameter(lpHull->mpaRungs, lParam0, lNearest.muRung,
                                                lDirection);

            lfDistance = rw::math::vpu::Dot(lDirection, lPosition - lNearest.mPosition);
            if (lfDistance > 0.0f)
            {
                // Tangent points "behind" lPosition -> advance to later rungs.
                while (static_cast<u32>(lNearest.muRung + 1) < lpSection->GetNumSegments())
                {
                    lNearest.muRung              = static_cast<u8>(lNearest.muRung + 1);
                    lNearest.mfParamAlongSection = static_cast<f32>(lNearest.muRung);

                    const VecFloat lParam(lNearest.mfParamAlongSection);
                    lpSection->CalcTransformAtParameter(lpHull->mpaRungs, lParam, lNearest.muRung,
                                                        lNearest.mPosition, lDirection, lRight);

                    lfDistance = rw::math::vpu::Dot(lDirection, lPosition - lNearest.mPosition);
                    if (!(lfDistance > 0.0f))
                        break;
                }
            }
            else
            {
                // Tangent points "ahead" of lPosition -> step back to earlier rungs.
                while (lNearest.muRung > 1)
                {
                    lNearest.muRung              = static_cast<u8>(lNearest.muRung - 1);
                    lNearest.mfParamAlongSection = static_cast<f32>(lNearest.muRung);

                    const VecFloat lParam(lNearest.mfParamAlongSection);
                    lpSection->CalcTransformAtParameter(lpHull->mpaRungs, lParam, lNearest.muRung,
                                                        lNearest.mPosition, lDirection, lRight);

                    lfDistance = rw::math::vpu::Dot(lDirection, lPosition - lNearest.mPosition);
                    if (lfDistance >= 0.0f)
                        break;
                }
            }

            WalkLaneLeft(lpHull, &lNearest.muSection, &lNearest.muRung,
                         &lNearest.mfParamAlongSection);

            lpSection = lpHull->GetSection(lNearest.muSection);
            const VecFloat lParamF(lNearest.mfParamAlongSection);
            lpSection->CalcTransformAtParameter(lpHull->mpaRungs, lParamF, lNearest.muRung,
                                                lNearest.mPosition, lDirection, lRight);

            lResult = lNearest.mPosition - lRight * 2.25f   /* ARTIST flt_82009A74: the drop below the lane (DWARF names no constant) */;
        }
        else
        {
            lResult = lNearest.mPosition;   // used verbatim when the rung is not valid
        }

        lOut = lResult;
        return lNearest.mbValid;
    }

    // BrnDirectorWorldMap.h:67 / body @0x8223BA78.
    // As GetSafePositionNearest, but biases the lane walk by lDisplacement. For a negligible
    // displacement it forwards to GetSafePositionNearest; otherwise the direction test adds the
    // displacement, so the walk settles where the lane frame straddles lPosition + lDisplacement.
    // DWARF :276: lNearest (:288) and lpHull (:291), then lDirection (:297), lRight (:298), lpSection (:299) and
    // lfDistance (:303) in the block of a valid rung; lNearest is assigned from the returned LanePosition (the
    // 32-byte ld / std copy at 0x8223BB50..0x8223BB6C).
    bool WorldMap::GetSafePositionNearestPointWithDisplacement(Vector3 lPosition,
                                                               Vector3 lDisplacement,
                                                               Vector3& lOut) const
    {
        CGS_ASSERT_AT(meLoadingState == E_LOADING_STATE_LOADED,
                   "meLoadingState == E_LOADING_STATE_LOADED", CGS_ARTIST_FILE, 278);

        lOut = lPosition;   // stvx128 v126 -> lOut (initial store)

        if (rw::math::vpu::MagnitudeSquared(lDisplacement) < 1.0f)   /* ARTIST 0x82001C98: below this squared displacement the plain query answers (DWARF names no constant) */
            return GetSafePositionNearest(lPosition, lOut);

        LanePosition lNearest;
        lNearest = GetLanePositionNearestPointWithDisplacement(lPosition, lDisplacement);
        const BrnTraffic::Hull* lpHull =
            mpTrafficData.operator->()->mpapHulls[lNearest.muHullIndex];

        Vector3 lResult;

        if (lNearest.mbValid)
        {
            Vector3 lDirection;
            Vector3 lRight = rw::math::vpu::GetVector3_Zero();
            const BrnTraffic::Section* lpSection = lpHull->GetSection(lNearest.muSection);
            f32 lfDistance;

            const VecFloat lParam0(lNearest.mfParamAlongSection);
            lpSection->CalcDirectionAtParameter(lpHull->mpaRungs, lParam0, lNearest.muRung,
                                                lDirection);

            // vmsum3fp(dir,disp) - vmsum3fp(dir, pos - lPosition) == Dot(dir, disp + lPosition - pos).
            lfDistance = rw::math::vpu::Dot(lDirection, lDisplacement)
                       - rw::math::vpu::Dot(lDirection, lNearest.mPosition - lPosition);
            if (lfDistance > 0.0f)
            {
                while (static_cast<u32>(lNearest.muRung + 1) < lpSection->GetNumSegments())
                {
                    lNearest.muRung              = static_cast<u8>(lNearest.muRung + 1);
                    lNearest.mfParamAlongSection = static_cast<f32>(lNearest.muRung);

                    const VecFloat lParam(lNearest.mfParamAlongSection);
                    lpSection->CalcTransformAtParameter(lpHull->mpaRungs, lParam, lNearest.muRung,
                                                        lNearest.mPosition, lDirection, lRight);

                    lfDistance = rw::math::vpu::Dot(lDirection, lDisplacement)
                               - rw::math::vpu::Dot(lDirection, lNearest.mPosition - lPosition);
                    if (!(lfDistance > 0.0f))
                        break;
                }
            }
            else
            {
                while (lNearest.muRung > 1)
                {
                    lNearest.muRung              = static_cast<u8>(lNearest.muRung - 1);
                    lNearest.mfParamAlongSection = static_cast<f32>(lNearest.muRung);

                    const VecFloat lParam(lNearest.mfParamAlongSection);
                    lpSection->CalcTransformAtParameter(lpHull->mpaRungs, lParam, lNearest.muRung,
                                                        lNearest.mPosition, lDirection, lRight);

                    lfDistance = rw::math::vpu::Dot(lDirection, lDisplacement)
                               - rw::math::vpu::Dot(lDirection, lNearest.mPosition - lPosition);
                    if (lfDistance >= 0.0f)
                        break;
                }
            }

            WalkLaneLeft(lpHull, &lNearest.muSection, &lNearest.muRung,
                         &lNearest.mfParamAlongSection);

            lpSection = lpHull->GetSection(lNearest.muSection);
            const VecFloat lParamF(lNearest.mfParamAlongSection);
            lpSection->CalcTransformAtParameter(lpHull->mpaRungs, lParamF, lNearest.muRung,
                                                lNearest.mPosition, lDirection, lRight);

            lResult = lNearest.mPosition - lRight * 2.25f   /* ARTIST flt_82009A74: the drop below the lane (DWARF names no constant) */;
        }
        else
        {
            lResult = lNearest.mPosition;
        }

        lOut = lResult;
        return lNearest.mbValid;
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNTRAFFICHULL
