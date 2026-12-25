#pragma once

// BrnAI::ResetOnTrackManager -- owner of the AI "reset a stranded/off-track race car back
// onto the route" subsystem. In this batch ONLY GetAICar (@0x82765878) is bodied; the
// remaining ~50 DWARF methods (including Construct @0x82791A48) are declared-only for shape
// coherence.
//
// ⭐⭐ WHY THIS MATTERS NOW, AND WHAT IT ACTUALLY COSTS (MEASURED 2026-08-25, crash-recovery
// wave). This class is the ONLY thing standing between a crashed car and a drivable one: the
// crash exit lands mbToBeResetOnTrack on the RaceCar, and everything below
// ActiveRaceCar::RequestPlaceOnTrack is already real and live. Counted from the ARTIST export
// set, the direct closure is 37 functions / 5,307 instructions (33 of them this class,
// ~4,750 insns) -- more than double the "~2500" the crash briefs have been carrying.
//
// ⚠️⚠️ THE PARAGRAPH BELOW IS 2026-08-25 HISTORY AND ITS HEADLINE IS NOW FALSE -- READ THIS
// FIRST. It said "THE MANAGER IS NOT THE BLOCKER -- the AI module does not run at all", and it
// was true on the day it was written. It stopped being true on 2026-08-26 (aimodule slice 1):
// AIModule::{Construct, Prepare, LoadMapData} are real bodies in GameSource/World/AI/
// BrnAIModule.cpp, AI.dat loads, "WorldMapData" resolves, and THIS OBJECT IS CONSTRUCTED against
// a bound road network -- measured on the boot log with a falsifying control
// (AISectionsData::muVersion reads 12 over 7639 sections / 3273824 B). AIModuleIO::OutputBuffer
// has a real member layout and a real Construct. AIModule::Construct now also builds the
// 35-entry AI-car array this manager indexes (2026-08-26, aicar_reset).
// ⭐⭐⭐ UPDATED 2026-08-26 (resetpump wave): THE FIRST TWO ITEMS BELOW ARE DONE AND THIS
// CLASS'S Update NOW HAS A CALLER. WriteUpdatedAIData and GenerateAboveGroundLineTests are
// both landed, AIModule::Update runs (a minimal-complete slice), and a real reset-on-track
// request has been resolved by ProcessResetOnTrackRequest on a booted run --
// `[rot] request resolved: car 0 type 1 -> FAILURE (consumer uses GetResetCoords) resetCount 1`
// -- after which RCEM::ProcessResetOnTrackResultQueue put the car back on the road.
// ⭐⭐⭐ UPDATED 2026-09-03 (aiwave A11): SIX OF THE SEVEN PLACEMENT STRATEGIES ARE REAL AND A
// REQUEST CAN NOW RESOLVE TO E_STATE_SUCCESS WITH A ROAD POSE. The line that stood here --
// "AND THE ANSWER IS STILL E_STATE_FAILURE ON EVERY REQUEST ... every AICar is INACTIVE" -- is
// history: the AI car feed landed, and the strategies now live in
// BrnResetOnTrackManager.cpp (Scan{Backwards,Forwards}AlongExtrapolatedRoute,
// GetRoadSideForStartingLine, ConvertNodesToPositionAndDirection, DeterminePositionBetweenNodes,
// ResetNearRoutelessPlayer, ResetAwayFromPlayer, EnsureAIIsDrivingSameDirectionAsPlayer and the
// three ResetFixedDistance* entry points) and BrnResetOnTrackManager_AvoidObstacles.cpp
// (AvoidObstacles, TestSectionHNG, TestRecentResets). Parked at the time of this note, each
// reporting itself once: ResetAheadFromSideTurnings (reset type 5), PlayerIsLookingBackwards,
// TestCarHNG, and ComputeInitialCoordinatesStandard's geometry arm (reset type 1, which therefore
// still answered FAILURE and recovered a crashed car through the consumer's GetResetCoords
// fallback). [2026-09-23] Since landed: ResetAheadFromSideTurnings (crash parity G07-D2, fddfdf18),
// PlayerIsLookingBackwards (G07-D3, 57bf4a4d) and TestCarHNG with both traffic legs (G07-D1).
// ⭐ PushResetOnTrackRequest ALSO GREW ITS DE-DUPLICATION SCAN in the same wave; without it the
// 35-slot queue overflowed in ~75 frames whenever more than one car was waiting, because the
// sender re-posts every frame BY DESIGN. See that function's own banner.
// ⭐ WHAT IS ACTUALLY LEFT (2026-08-26, measured):
//     * [DONE] RaceCarEntityModule::WriteUpdatedAIData @0x822D1FC8 -- landed; mbPlayerDataSet is
//       set every frame and AIModule::Update's body runs.
//     * [LANDED, AND MEASURED TO CHANGE NOTHING YET] VehicleManager::GenerateAboveGroundLine-
//       Tests @0x82633990. The producer runs and posts the query; [collision-tag]
//       aboveGroundValid is STILL 0 on every sample, because the SceneManager fine-query
//       pipeline that would ANSWER it is stubbed in five places. So no car is in the AI section
//       system yet and this manager's ring stays empty -- see that function's own banner.
//     * the 28 geometry siblings (Scan*/Avoid*/Convert*/Test*HNG/...) are still absent; they are
//       parked at their own sites in the .cpp, each behind the console's own gate. They are what
//       would turn the FAILURE answers into SUCCESS answers (a road pose instead of the car's
//       own last pose) -- an improvement, not a blocker.
//
// Reference: scratchpad resetontrack_log.md. OFFSET AUTHORITY = the X360 asm of GetAICar; member NAMES/TYPES/ORDER = DWARF
// (references/DecFIGS/.../BrnResetOnTrackManager.h). Pinned layout:
//   mResetOnTrackRequestQueue @0x000  Array<ResetOnTrackRequest,35u>  (35*16 + s32 miCount
//                                     == 0x230 + 4 == 0x234)
//   <pad>                     @0x234  0xC bytes -> 16-align the ring at 0x240
//   mRecentResets             @0x240  FixedRingBuffer<RecentResetEntry,8> (mpData=this+0x260)
//   mpAISectionData           @0x360  ResourcePtr<AISectionsData> (0x20)
//   mpaAICars                 @0x380  AICar*                       (GetAICar base; stride 0x1560)
//   mePlayerGlobalRaceCarIndex@0x384  EGlobalRaceCarIndex
//   miResetCount              @0x388  s32
//   mCamera                   @0x390  BrnDirector::Camera::Camera (0x160 -> ends 0x4F0;
//                                     +0x38C..+0x38F is alignment padding)
//   mRandom                   @0x4F0  CgsNumeric::Random (0x30)
//   mHelperNodeNext/Prev      @0x520 / @0x530 RouteNode (16B each)
//   mResetOnTrackDebugComponent@0x540 original X360 component size 0x870 -> footprint 0xDB0
//
// ⚠️⚠️ SIZE CORRECTED 2026-08-25 (aimodule wave) -- THE DEBUG COMPONENT WAS DECLARED
// 0x540 BYTES TOO SMALL, AND THE OLD COMMENT DESCRIBED THE MISTAKE. It read "opaque 0x330 ->
// footprint 0x870", i.e. it used 0x870 as the manager's END. The X360 Construct @0x82791A48
// settles it -- its LAST store is `*(this + 3488) = 60` (0xDA0), and between 1344 (0x540) and
// there it builds TWO ring buffers inside the component (mpData = this+1392 cap 16, and
// mpData = this+2704 cap 16) plus a 7-byte flag block at this+3480. So 0x870 is the
// COMPONENT'S OWN SIZE (1344 + 2160 == 3504 == 0xDB0) and 0xDB0 is the footprint. Everything
// below 0x540 cross-checks exactly (mCamera 0x390 + 0x160 == 0x4F0 == mRandom; mRandom + 0x30
// == 0x520; two 0x10 helper nodes == 0x540), which is what makes the last member the only one
// that could be wrong -- and it was.
// A faithful Construct against the old declaration would have written 1344 bytes past the end
// of the member, into the AIModule this object is EMBEDDED IN. Nothing had fired only because
// nothing had ever constructed it. Same family as the console-sized blob memcpy'd out of a
// differently-sized host type.
//
// NOTE vs container namespaces: `Array<T,N>` is GLOBAL (CgsArray.h declares it with no
// namespace; CgsContainers::Array is only the DWARF mangling). FixedRingBuffer is in
// CgsContainers. RecentResetEntry (32B) is defined nested here matching the committed
// BrnResetOnTrackManagerTypes.h layout; this header intentionally does NOT include that
// types header, since C++ forbids re-opening the ResetOnTrackManager struct the types header
// partially declares -- the two headers own layout-identical RecentResetEntry definitions,
// mirroring the established placeholder-vs-real-home pattern elsewhere in the tree.

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include <cstddef>   // offsetof

#include "types.hpp"
#include "GameSource/BurnoutConstants.h"                               // EGlobalRaceCarIndex
#include "BrnCommonTypes.h"                                            // Vector3
#include "GameSource/World/AI/SharedIO/BrnAIModuleRequestInterface.h" // AIModuleIO::ResetOnTrackRequest (16B)
#include "GameSource/World/AI/ResetOnTrack/BrnResetOnTrackDebugComponent.h"
#include "GameShared/GameClasses/Containers/CgsRingBuffer.h"          // CgsContainers::FixedRingBuffer
#include "GameShared/GameClasses/Containers/CgsArray.h"               // Array<T,N> (global)
#include "GameShared/GameClasses/Numeric/CgsRandom.h"                 // CgsNumeric::Random (0x30)
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"   // CgsResource::ResourcePtr
#include "GameSource/World/AI/Route/BrnRoute.h"                     // BrnAI::RouteNode (mHelperNode*)
#include "GameSource/Director/Camera/Camera.h"                     // BrnDirector::Camera::Camera (mCamera)

namespace BrnAI
{
    struct AICar;                 // pointer-only here (opaque, sizeof == 0x1560 == 5472)
    struct AISectionsData;        // resource type held by ResourcePtr
    struct ResetOnTrackDebugComponent;
    // ⚠️ CORRECTED 2026-08-26 (aicar_reset wave). This was `struct AIModuleResultInterface;` at
    // BrnAI scope -- a DIFFERENT, never-defined type from the real one, which lives in the nested
    // AIModuleIO namespace (BrnAIModuleResultInterface.h). Nothing had noticed because Update was
    // declaration-only: the moment a body dereferenced the parameter it would have been an
    // incomplete-type error at best, and had a BrnAI::AIModuleResultInterface ever been defined,
    // an ODR fork at worst. [[shadowing redeclarations]] / [[ODR forks link silently]].
    namespace AIModuleIO { struct AIModuleResultInterface; }
    using AIModuleIO::AIModuleResultInterface;

    struct AISection;             // SharedClasses/AI/AISectionsResourceType.h (pointer-only here)
    struct NearbyVehicles;        // the AI driver's nearby-vehicle set (TestCarHNG's 2nd argument)

    // ---- ADDITIVE (aiwave A11, 2026-09-03) -----------------------------------------------
    // DWARF BrnResetOnTrackManager.h:50 -- the extrapolation budget selector
    // ScanBackwardsAlongExtrapolatedRoute takes in r7. The X360 turns it straight into the
    // backwards generate-count: `subfic/subfe/clrrwi/addi` @0x827848BC..0x827848D4 computes
    // (leExtrapolateType == eExtrapolateType_RaceStart) ? 16 : 8, and the same value gates the
    // function's trailing "did we run out of road" arm (@0x82784BE4 `cmpwi r14, 1`).
    enum EExtrapolateType
    {
        eExtrapolateType_RaceStart = 0,
        eExtrapolateType_RoadRage  = 1,
    };

    // DWARF BrnResetOnTrackManager.h:43 -- BrnAI::ResetData, namespace scope.
    // The 48-byte out-parameter every Compute*/Reset* placement strategy fills.
    // ComputeInitialCoordinatesStandard @0x82783DD8 writes it as
    //     `*out = lpAISection`                      (stw  r26)
    //     `stvx128 v126, r26, 16`  -> the position
    //     `stvx128 v127, r26, 32`  -> the direction
    // and ComputeResetOnTrack passes the same 48-byte stack block to every strategy, so the
    // shape is the strategies' shared contract rather than one function's local. The section
    // pointer is opaque here (AISection's own home is the AI section-data TU, unmounted).
    struct CGS_ALIGN(16) ResetData
    {
        const AISection* mpAISection;   // +0x00
        Vector3     mPosition;     // +0x10
        Vector3     mDirection;    // +0x20
    };

    struct ResetOnTrackManager
    {
        friend struct ResetOnTrackDebugComponent;

        // DWARF BrnResetOnTrackManager.h:78. 32-byte element. Layout-identical to the copy in
        // the committed BrnResetOnTrackManagerTypes.h (Vector3 mPosition@0 + f32 mfTime@0x10,
        // padded to 32 by the 16-byte align).
        struct CGS_ALIGN(16) RecentResetEntry
        {
            Vector3 mPosition; // +0x00
            f32     mfTime;    // +0x10
        };

        // ---- public API -------------------------------------------------------------------
        // X360 0x82791A48. Called from EXACTLY ONE site in the whole image: AIModule::Prepare
        // @0x82798070 stage 3.
        void Construct(CgsResource::ResourcePtr<AISectionsData> lAISectionData, AICar* lpaAICars);

        // Has Construct bound a road network? (Raw test, no assert.)
        bool HasAISectionData() const { return mpAISectionData.HasMemoryResource(); }
        const AICar* GetAICarArray() const { return mpaAICars; }

        // ⭐⭐⭐ @0x8279A890. THE PUMP (aicar_reset wave 2026-08-26). Age the recent-reset ring,
        // drain the pending request queue into ProcessResetOnTrackRequest, then refresh every
        // ACTIVE car's reset-on-track section.
        //
        // THE FOURTH ARGUMENT IS THE PLAYER'S CAMERA, BY VALUE (DWARF :83 `Update(
        // AIModuleResultInterface*, EGlobalRaceCarIndex, float32_t, Camera)`). AIModule::
        // UpdateResetOnTrackManager copy-constructs it from its own mCamera (0x8279AC10..0x8279AC24,
        // passed in r7 -- r6 is the GPR slot f1 burns on this ABI), and the callee's first act after
        // storing the player index is `Camera::operator=(this + 0x390, r7)` (0x8279A8E8..0x8279A8F0).
        // Its one reader is PlayerIsLookingBackwards (mTransform.At(), this + 0x3B0).
        // ⛔ CORRECTED 2026-09-22 (crash parity G08-D2): the parameter was dropped and mCamera was
        // an unwritten u8[0x164] at +0x38C, so PlayerIsLookingBackwards was parked to false.
        void Update(AIModuleResultInterface* lpResults, EGlobalRaceCarIndex lePlayer, f32 lfTime,
                    BrnDirector::Camera::Camera lCamera);

        // @0x82799D38. Resolve ONE request: compute a reset pose, publish a ResetOnTrackResult
        // (SUCCESS with the pose, or FAILURE so the consumer falls back to the car's own
        // reset-coords ring), and remember it in mRecentResets.
        void ProcessResetOnTrackRequest(const AIModuleIO::ResetOnTrackRequest* lpRequest,
                                        AIModuleResultInterface* lpResults, f32 lfTime);

        // @0x82797D78. Dispatch on the request's reset type to one of seven placement
        // strategies, then run AvoidObstacles. Returns false when no pose could be found.
        bool ComputeResetOnTrack(ResetData* lpOutCoords,
                                 const AIModuleIO::ResetOnTrackRequest* lpRequest);

        // @0x82783DD8. Reset type 1 (E_RESET_TYPE_STANDARD) -- the type the CRASH EXIT uses.
        bool ComputeInitialCoordinatesStandard(ResetData* lpOutCoords,
                                               EGlobalRaceCarIndex leGlobalRaceCarIndex);

        // @0x82769E88. Append a reset-on-track request to mResetOnTrackRequestQueue
        // (forwards to Array<ResetOnTrackRequest,35>::Append). Declared-only here; the body
        // lands with the ResetOnTrackManager TU. Called by BrnAI::BuzzBy::StartABuzzBy.
        void PushResetOnTrackRequest(const AIModuleIO::ResetOnTrackRequest* lpRequest);
        // ...remaining DWARF methods elided from this minimal home...

    private:
        Vector3 ComputeNearestPositionInSegment(Vector3 lPosition, Vector3 lStart, Vector3 lEnd);
        f32 ComputeAISectionWidth(const AISection* lpSection, Vector2 lDirection);
        bool UpdateResetOnTrackSectionUsingRoute(AICar* lpCar);
        void UpdateResetOnTrackSectionUsingCurrentSection(AICar* lpCar);
        AICar* GetAICar(EGlobalRaceCarIndex leGlobalRaceCarIndex);   // @0x82765878 (this batch)

        // =========================================================================================
        // THE PLACEMENT STRATEGIES (aiwave A11, 2026-09-03). Bodied in
        // BrnResetOnTrackManager.cpp and BrnResetOnTrackManager_AvoidObstacles.cpp.
        // Every prototype below is the DecFIGS DWARF's own
        // (references/DecFIGS/.../BrnResetOnTrackManager.h:227-350), NOT inferred from a call
        // site; the DWARF spells the out-parameter type `ResetData *`, which is BrnAI::ResetData
        // (same three members, same order). Addresses from the ARTIST index.
        //
        // THE PPC FLOAT-ARG GPR SKIP BITES TWICE HERE. ComputeResetOnTrack's case-6 arm
        // @0x82797EAC..0x82797EBC sets r4 (the out block), r6 (`lwz r6, 0(r25)` == the request's
        // GLOBAL RACE CAR INDEX) and f1 (`lfs f1, 8(r25)` == the reset DISTANCE) -- r5 is never
        // written because f1 burns it. Read as a C list that is
        // (ResetData*, f32 lfResetDistance, EGlobalRaceCarIndex), exactly the DWARF's :239.
        // Same shape in ScanBackwardsAlongExtrapolatedRoute: r4/r5 are the two out-references,
        // f1 the distance, and the EExtrapolateType lands in r7 (r6 burned by f1).
        // =========================================================================================

        // @0x827908F0 (DWARF :239). Reset type 6 (E_RESET_TYPE_BEHIND_PLAYER_RACE_START): walk the
        // road BEHIND the player until lfResetDistance metres of "aheadness" have been spent, then
        // place the car across that portal pair at a per-car side of the road.
        bool ResetFixedDistanceBehindPlayerAtStartOfRace(ResetData* lpResetData,
                                                        f32 lfResetDistance,
                                                        EGlobalRaceCarIndex leCarIndex);

        // @0x82790628 (DWARF :246). Reset types 2/3 -- the same backwards walk with the
        // road-centre interpolant and the player's driving direction enforced.
        bool ResetFixedDistanceBehindPlayer(ResetData* lpResetData, f32 lfResetDistance);

        // @0x827907D8 (DWARF :320). Reset type 4 -- forwards, then the direction is NEGATED
        // (the car is placed on-coming).
        bool ResetFixedDistanceAheadOfPlayer(ResetData* lpResetData, f32 lfResetDistance);

        // @0x827909F0 (DWARF :236). Reset type 5 (and type 3 while the player looks backwards):
        // join the player's route from a side turning ahead, else 160..200 m ahead on the route,
        // else 25 m behind it.
        bool ResetAheadFromSideTurnings(ResetData* lpResetData);

        // @0x827852C0 (DWARF :282; an X360 EXPORT HOLE -- ppcdis 0x827852C0..0x82785DC8, PS3
        // witness 0xA164E4). Type 5's first try: the first junction >= 100 m up the player's route,
        // the side road that runs back into it, walked outwards until the join point leaves the
        // player's 20-degree cone.
        bool ScanForwardsAndAlongJunction(ResetData* lpResetData);

        // @0x82784FD8 (DWARF :365). The point on the entrance->exit portal segment whose bearing
        // from the player crosses lfAngleToJoin (a cosine), clamped to the segment's ends.
        Vector3 InterpolatePositionFromAngle(Vector2 lPlayerPosition, Vector2 lPlayerDirection,
                                             Vector3 lEntranceNodePosition,
                                             Vector3 lExitNodePosition, f32 lfAngleToJoin);

        // @0x82784148 (DWARF :326). Reset type 7, and the fallback of the two fixed-distance
        // strategies: pick a random AI section more than 2 km away and face its middle.
        bool ResetAwayFromPlayer(ResetData* lpResetData);

        // @0x827844D8 (DWARF :306). The fallback of the RACE-START strategy: place the car across
        // the player's own reset-on-track portal pair, forced BEHIND the player.
        bool ResetNearRoutelessPlayer(ResetData* lpResetData);

        // @0x82778000. Dot(player AICar direction, mCamera's At row) < 0.0.
        bool PlayerIsLookingBackwards();

        // @0x82778088 (DWARF :230). Flip the computed direction when it opposes the player's.
        void EnsureAIIsDrivingSameDirectionAsPlayer(const AICar* lpPlayerAICar,
                                                    ResetData* lpResetData);

        // @0x827847D0 / @0x82784C40 (DWARF :263 / :266). Walk the player's extrapolated route and
        // return the portal pair straddling lfResetDistance metres of signed along-heading
        // distance. Both write mHelperNodePrev/mHelperNodeNext and hand back pointers to them.
        bool ScanBackwardsAlongExtrapolatedRoute(const RouteNode*& lpPrevNode,
                                                 const RouteNode*& lpNextNode,
                                                 f32 lfResetDistance,
                                                 EExtrapolateType leExtrapolateType);
        bool ScanForwardsAlongExtrapolatedRoute(const RouteNode*& lpPrevNode,
                                                const RouteNode*& lpNextNode,
                                                f32 lfResetDistance);

        // @0x82784378 (DWARF :242). The [0.25, 0.75] lateral interpolant a starting-grid car gets:
        // a jittered offset from the road centre, mirrored on odd car indices.
        f32 GetRoadSideForStartingLine(const RouteNode* lpNextNode, s32 liRaceCarIndex);

        // @0x82790300 (DWARF :294). Turn the two nodes into a world pose: interpolate each node's
        // first boundary line at lfRoadSide, lerp between them by lfResetDistance, and normalise
        // the prev->next direction.
        bool ConvertNodesToPositionAndDirection(const RouteNode* lpPrevNode,
                                                const RouteNode* lpNextNode,
                                                f32 lfRoadSide, f32 lfResetDistance,
                                                ResetData* lpResetData);

        // @0x82785DC8 (DWARF :330). Where between the two portals the requested along-heading
        // distance falls (clamped to the segment ends).
        Vector3 DeterminePositionBetweenNodes(Vector3 lPrevPortalPosition,
                                              Vector3 lNextPortalPosition,
                                              const AICar* lpPlayerAICar, f32 lfResetDistance);

        // @0x827941E0 (DWARF :227). Sweep the pose sideways until it clears the hard-no-go lines,
        // the recent resets and the nearby cars.
        bool AvoidObstacles(const AIModuleIO::ResetOnTrackRequest* lpRequest,
                            ResetData* lpResetData);

        // @0x82785F90 / @0x82790BD8 / @0x82778130 (DWARF :344 / :341 / :350).
        bool TestSectionHNG(const AISection* lpAISection, Vector2 lStartPos, Vector2 lEndPos);
        bool TestCarHNG(const AISection* lpAISection, const NearbyVehicles* lpaNearbyVehicles,
                        Vector2 lPosition, Vector2 lDirection, f32 lfSpeed);
        bool TestRecentResets(Vector3 lTestPosition);

    private:
        // +0x000 : 35 pending reset requests (16B each) + trailing s32 miCount@0x230.
        //          sizeof == 0x234. `Array` is the GLOBAL container (CgsArray.h).
        CgsContainers::Array<AIModuleIO::ResetOnTrackRequest, 35u> mResetOnTrackRequestQueue;

        // +0x234 : align pad to the 16-aligned ring buffer at 0x240.
        u8 mPad0234[0x0C];

        // +0x240 : 8-deep recent-reset history ring (backing maData @+0x260..+0x360).
        CgsContainers::FixedRingBuffer<RecentResetEntry, 8> mRecentResets;

        // +0x360 : the AI section data the manager resets cars onto.
        CgsResource::ResourcePtr<AISectionsData> mpAISectionData;

        AICar*              mpaAICars;                  // +0x380  race-car array (GetAICar base)
        EGlobalRaceCarIndex mePlayerGlobalRaceCarIndex; // +0x384
        s32                 miResetCount;               // +0x388

        // +0x390 : the player's camera as of this frame's Update (DWARF :336). Console seat +0x390,
        // 16-aligned by its Matrix44Affine; +0x38C..+0x38F is padding. On the host the Camera widens
        // its three pointer members, so parity is BY NAME (the _AssertLayout pins are relative).
        BrnDirector::Camera::Camera mCamera;

        // +0x4F0 : buffered PRNG for reset-position jitter.
        CgsNumeric::Random mRandom;

        // +0x520 / +0x530 : the two scratch route nodes the Scan* strategies fill and hand back
        // by pointer. TYPED 2026-09-03 (aiwave A11) -- they were `u8[0x10]` blobs, which is why
        // nothing could read them by name. DWARF BrnResetOnTrackManager.h:340/:341 declares both
        // as `RouteNode`, and the X360 writes them field-for-field at the RouteNode offsets
        // (ScanBackwards @0x82784B18..0x82784B3C: `stfs +0` x, `stfs +4` y, `stfs +8` distance,
        // `sth +0xC` section index, `stb +0xE` PORTAL index).
        //
        RouteNode mHelperNodeNext;
        RouteNode mHelperNodePrev;

        // +0x540 : embedded debug component. ARTIST Construct @0x82791A48 initializes it
        // and registers it immediately after the reset-history ring; the component owns its
        // named declaration and typed fixed ring buffers.
        ResetOnTrackDebugComponent mResetOnTrackDebugComponent;

    private:
        // ---- DWARF static perf-mon handles (BrnResetOnTrackManager.h:349-351). ----
        static s32 miInitialCoordinatesPM;   // "ROT, Initial coordinates"
        static s32 muAvoidHNGPM;             // "ROT, avoid obstacles"
        static s32 muTestLineHNGPM;          // "ROT, test HNG"

        // DWARF BrnResetOnTrackManager.h:301..:327, defined in BrnResetOnTrackManager.cpp.
        static const s32 KI_SWEEP_MAX_ATTEMP_COUNT;
        static const f32 KF_SWEEP_DISTANCE;
        static const f32 KF_LOOK_AHEAD_MIN_DISTANCE;
        static const f32 KF_LOOK_BACK_DISTANCE;
        static const f32 KF_CENTRAL_RESERVATION_OFFSET;
        static const f32 KF_RECENT_RESET_TIMEOUT;
        static const f32 KF_NEAR_PLAYER_RESET_AHEAD_DISTANCE;
        static const f32 KF_VEHICLE_BOUNDING_SPHERE_RADIUS;
        // -Cos(110 degrees), the dot a route direction must exceed (slot 0x82CD2774, initialiser
        // 0x82C691A8); read by UpdateResetOnTrackSectionUsingRoute at 0x827862CC.
        static const f32 KF_CAR_ROUTE_DIRECTION_TOLERANCE;
        static const f32 KF_RESET_AHEAD_VARIABILITY;
        // The PS3 body of GetResetDistanceBehindPlayer reads it; no ARTIST function does.
        static const f32 K_SLOW_ENOUGH_FOR_DISTANT_RESET;
        static const f32 KI_NEAR_PLAYER_RESET_BEHIND_DISTANCE_CLOSE;
        static const f32 KI_NEAR_PLAYER_RESET_BEHIND_DISTANCE_FAR;
        static const f32 KF_MAX_RESET_DISTANCE;
        static const f32 KF_CAR_WIDTH;
        static const f32 KF_CAR_LENGTH;
        static const f32 KF_MIN_SIDEWAYS_SEPERATION;
        static const f32 KF_TOO_CLOSE_TO_JOIN_FROM_SIDE;
        static const f32 KF_JUNCTION_START_RATIO;

        // Pointer-free spine offset pin (never called; offsetof reaches the private member from
        // inside the class).
        static void _AssertLayout();
    };
}

#ifndef CGS_ARTIST_BRNRESETONTRACKMANAGER_H_FILE
#define CGS_ARTIST_BRNRESETONTRACKMANAGER_H_FILE "..\\..\\..\\GameSource\\World/AI/ResetOnTrack/BrnResetOnTrackManager.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnAI {
    // X360 0x82765878. Private helper; called by 17 sites (PlayerIsLookingBackwards,
    // ComputeInitialCoordinatesStandard, ResetAwayFromPlayer, ...).
    //
    // Two range asserts (E_GLOBAL_RACE_CAR_INDEX_0 <= index < E_GLOBAL_RACE_CAR_INDEX_COUNT ==
    // 35), then return &mpaAICars[index]: the X360 forms 0x1560*index + mpaAICars
    // (sizeof(AICar) == 0x1560 == 5472). AICar is opaque here (its full layout is another TU's),
    // so the element address is computed by the X360-attested byte stride rather than by
    // pointer subscript on the incomplete type -- the result is the same &mpaAICars[index].
    //
    // ⚠️ CORRECTION 2026-08-26 (aimodule wave) -- THE PREVIOUS NOTE HERE WAS WRONG, AND IT WAS
    // WRONG IN THE EXPENSIVE DIRECTION: it asserted "an x64 AICar is not 0x1560 bytes" and told
    // the next wave to rewrite this as `&mpaAICars[index]`. MEASURED, not reasoned:
    //     sizeof(BrnAI::AICar) == 5472 == 0x1560 on this host, exactly the console stride.
    // The committed BrnAICar.h is an explicitly-padded reproduction of the 32-bit layout whose
    // last member ends at 0x1551, and Vector3's 16-byte alignment rounds the object to 0x1560.
    // So the console constant below is byte-correct here and must NOT be "fixed".
    // ⛔ It is correct BY ACCIDENT OF THAT PAD MODEL, not by construction -- carve a pointer out
    // of one of BrnAICar.h's pads and it stops being true, silently, because every address the
    // wrong pitch produces is still inside the allocation. That is why BrnAICar.h now carries a
    // `static_assert(sizeof(AICar) == 0x1560)`: the compile gate is the tripwire, and if it ever
    // fires THEN this becomes `&mpaAICars[index]`.
    // ⚠️ CORRECTED 2026-08-26 (aicar_reset wave): the note that used to end this block said
    // "AIModule::Prepare passes this manager a NULL array today, so every caller of this helper
    // is unreachable until the array lands". THE ARRAY LANDED -- AIModule::maAICars[35] is a real
    // member and Prepare stage 3 passes it. This helper now returns a real object every call.
    inline AICar* ResetOnTrackManager::GetAICar(EGlobalRaceCarIndex leGlobalRaceCarIndex)
    {
        CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,
            "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0",
                CGS_ARTIST_BRNRESETONTRACKMANAGER_H_FILE, 419 /* ARTIST 0x827658A4 */);

        CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT,
            "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT",
                CGS_ARTIST_BRNRESETONTRACKMANAGER_H_FILE, 420 /* ARTIST 0x827658C8 */);


        static const u32 KU_AI_CAR_STRIDE = 0x1560;  // sizeof(AICar) == 5472 (X360-attested)
        return reinterpret_cast<AICar*>(
            reinterpret_cast<u8*>(mpaAICars) + KU_AI_CAR_STRIDE * static_cast<u32>(leGlobalRaceCarIndex));
    }
}
