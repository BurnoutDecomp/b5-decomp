#pragma once

// BrnAI::AICar -- the per-racer AI car state block (route / position / behaviour / per-frame
// flags) that the AI driver and the aggression state machine read while shadowing, overtaking
// and slamming a target car.
//
// MINIMAL-SLICE HOME (GROWN). This header began life letting BrnAIAggression.cpp compile its
// 35 function bodies against the AICar members/accessors they touch, using NAMED access (never
// raw offset casts). It is still NOT the full AICar layout -- the class is large (route data,
// nine Vector3 transforms, the section/portal indices, etc.); everything the bodied consumers
// do not touch is represented by explicit padding. Each grow carves the additionally-touched
// members out of the pads, names them from the DecFIGS BrnAICar.h DWARF, and pins EACH new
// offset with a static_assert. Existing members/offsets/asserts are kept byte-identical.
//
// GROWN by the AICar speed + route-progress core (BrnAICar.cpp: CalcDesiredSpeed /
// CalcPersonalitySpeed / CalcRoadRageSpeed / GetDecentSpeed / UpdateRaceDistance /
// UpdateRelativePositionToPlayer / NeedsNewRoute / UpdateRoute / UpdateRouteFinding /
// UpdateRouteFindingRace / CheckForSectionChange / CurrentSectionIsOK / GetBestSectionIndex /
// GetSectionIndexOfLastSectionInRoute). The newly-carved members and their X360-asm offsets:
//   meBehaviour            @+0x14B4 (5300)  -- CalcDesiredSpeed reads `meBehaviour != 1`
//   meSpeedSelectionMethod @+0x14BC (5308)  -- CalcDesiredSpeed switch discriminant
//   mfRouteTimer           @+0x14EC (5356)  -- UpdateRoute clears it on a fresh route
//   mfWrongWayTime         @+0x14F4 (5364)  -- CheckForSectionChange / UpdateRaceDistance timer
//   mfDistanceAheadOfPlayer@+0x14F8 (5368)  -- CalcDesiredSpeed gate / UpdateRaceDistance writes
//   mfRaceTimer            @+0x14FC (5372)  -- CalcDesiredSpeed "settled in race" gate (>15s)
//   mfAlternativeRouteTimer@+0x1500 (5376)  -- UpdateRouteFindingRace alt-route countdown
//   mfTimeInInvalidSection @+0x1514 (5396)  -- CheckForSectionChange invalid-section dwell timer
//   miRouteTimeStamp       @+0x1528 (5416)  -- UpdateRoute bumps it each fresh route
//   mbIsInGameMode         @+0x154B (5451)  -- UpdateRaceDistance schedule-accumulate gate
//   mbIsInShortcut         @+0x154C (5452)  -- (declaration-order filler between named members)
//   mbRouteRequested       @+0x154D (5453)  -- NeedsNewRoute result / route-finding "ask again"
//   mbIsInMasterRoute      @+0x154E (5454)  -- UpdateRoute clears it on a fresh route
//
// GROWN by the AICar::Update wave (2026-09-03, BrnAICar_Update.cpp: Update @0x82798F68 + its
// callees + the module-facing writers UpdateInRangeData / UpdateOutOfRangeData / Reset /
// OnModeStart). Carved out of the pads, each pinned with its DWARF line (references/DecFIGS/
// dwarfdump/GameSource/World/AI/BrnAICar.h) and its X360 offset:
//   mPosition              @+0x1430 (5168)  :657  -- Update's distance-to-player / validity source
//   mDirection             @+0x1440 (5184)  :658  -- SetDirection @0x8276B2C0 stores here
//   mLastRoutePosition     @+0x1480 (5248)  :664  -- UpdateRoute snapshot; IsExtrapolatedRouteGettingOld
//   mPlaceOnTrackPosition  @+0x1490 (5264)  :666
//   mPlaceOnTrackDirection @+0x14A0 (5280)  :667
//   mpDriver               @+0x14B0 (5296)  :670
//   mePersonalityType      @+0x14CC (5324)  :678
//   meResetSpeedType       @+0x14D0 (5328)  :679
//   mCarAssetAttribKey     @+0x14D8 (5336)  :682  -- SetDriver `ld r4,0x14D8`
//   mfPlaceOnTrackSpeed    @+0x150C (5388)  :695
//   mfBuzzFrequencyRatio   @+0x1510 (5392)  :696  -- UpdateOutOfRangeData writes min(1, speed/130)
//   mafScheduleOffsets     @+0x1518 (5400)  :698 (CalculateScheduleOffset out)
//   muResetOnTrackSectionIndex @+0x1530 (5424) :706
//   muResetOnTrackStartPortal  @+0x1538 (5432) :712
//   muResetOnTrackEndPortal    @+0x1539 (5433) :713
//   mbPlaceOnTrackRequested@+0x153C (5436)  :716
//   mbSectionChangedFlag   @+0x1540 (5440)  :720
//   mbIsInAir              @+0x1541 (5441)  :721  -- Update's last-good-position gate
//   mbIsInShowtime         @+0x1543 (5443)  :723
//   mbIsDrifting           @+0x1544 (5444)  :724
//   mbIsTouchingRaceCar    @+0x1545 (5445)  :725
//   mbIsInResetPairSection @+0x1551 (5457)  :737
// DWARF NAMES OF THE ALREADY-NAMED MEMBERS (kept as committed, other TUs read them by these
// names; the asm attests the ROLE, the DWARF the NAME):
//   mRight == mUnitRight :659 . mfSpeedInRange == mfActualInRangeSpeed :685 . mfSpeedOutOfRange
//   == mfDesiredSpeed :686 (Update stores CalcDesiredSpeed's result there; GetSpeed returns it
//   while OUT_OF_RANGE) . mfBuzzDistanceToPlayer == mfDistanceToPlayer :694 (Update writes
//   |mPosition - playerPos|) . muDefaultSectionIndex == muCurrentSectionIndex :707 .
//   muBestSectionIndex == muUnderCarSectionIndex :708 . muDestinationSectionIndex ==
//   muDestinationAISectionIndex :709 . mbHasBlockCheckpoints == mbUseBlockSections :717 .
//   mbUseAIShortcuts == mbCanUseAIShortcuts :718 . mbWantsAlternativeRoute ==
//   mbCanDeviateFromRoute :719 . mbForceStandardRoute == mbIsStartingRace :728 (Update zeroes
//   mfRaceTimer while it is set; OnModeStart sets it, OnModeStartRacing clears it) .
//   mbUseChosenDistanceFunction == mbIsOnline :736 (Update stores its lbIsOnline argument there
//   and skips CalcDesiredSpeed/CalculateScheduleOffset while it is set).
//
// OFFSET AUTHORITY is the X360 pseudocode/asm (the DecFIGS DWARF gives the names/types/order
// but is the PS3 build and is NOT offset-authoritative). The anchor is mAggressiveness @
// this+0x140C (5132). Every named offset below is pinned by a static_assert (the compile gate
// enforces them).
//
// VISIBILITY: the touched data members are exposed here (public) so the bodies can read them by
// name; the real class marks most of them private and reaches them through the inlined-away
// getters. A named field read is the faithful de-inlined form of the X360's direct
// `*(car+offset)` load.

// Order from ARTIST: the AI unity's start-up table opens with these headers' constants (0x82CD2544..0x82CD25A8).
#include "SharedClasses/BrnSharedConstants.h"
#include "GameSource/World/BrnWorldSharedConstants.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"
#include "SharedClasses/Physics/Props/BrnPropConstants.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"
#include <cstddef>                 // offsetof

#include "types.hpp"               // f32, s32, u8, ...
#include "BrnCommonTypes.h"        // Vector3 (rw::math::vpu::Vector3, 16-byte SIMD)
#include "GameSource/BurnoutConstants.h"                // ::EGlobalRaceCarIndex (Construct's argument; DWARF BrnAICar.h:86)
#include "GameSource/World/AI/Route/BrnRoute.h" // embedded scalar route
#include "GameSource/World/AI/BrnAIAggressiveness.h"   // BrnAI::Aggressiveness (embedded by value)
#include "GameSource/World/AI/BrnAISharedConstants.h"  // BrnAI::ERouteFindingStyle, BrnAI::EAICarState, EAISpeedSelectionMethod, EPersonalityType
#include "SharedClasses/AI/AISectionsResourceType.h"   // BrnAI::AISectionsData (full type: Update's callees index its sections), EResetSpeedType
#include "GameSource/World/AI/RaceBalancing/BrnRaceBalancingRoute.h"   // GraphType (mafScheduleOffsets, GetScheduleOffset)
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the inline setters' streamed asserts
#include "GameShared/GameClasses/Development/Log/CgsLog.h"     // CgsDev::Log::gpDebugPrint (SetIsInJunkyard)
#include "GameSource/Math/BrnMathUtils.h"                      // BrnMath::IsNormal (SetDirection / SetRight)
#include "rw/math/vpu/vector3_operation.h"                     // rw::math::vpu::IsValid

// The header's __FILE__ as ARTIST bakes it into the inline setters (0x820C4AE0).
#define CGS_ARTIST_BRNAICAR_H_FILE "..\\..\\..\\GameSource\\World/AI/BrnAICar.h"

namespace BrnAI
{
    struct AIDriver;                 // pointer-only collaborator (the aggression bodies never dereference it)   // (struct: matches BrnAIDriver.h:137 -- the class-key is part of the MSVC mangling)
    struct RouteNode;               // pointer-only return of GetNextRouteNode (full type in BrnRoute.h)
    struct Route;                   // mRoute home (full type in BrnRoute.h)
    struct RaceBalancingManager;    // the race rubber-band controller (ComputeTargetSpeed)

    // DWARF BrnAICar.h:48 -- where this car sits relative to the player, used by the
    // OUT_OF_RANGE / HANG_AROUND_AHEAD aggression states (read at AICar+0x14D4).
    enum ELocationRelativeToPlayer
    {
        E_RELATIVE_BEHIND_APPROACHING  = 0,
        E_RELATIVE_BEHIND_SEPARATING   = 1,
        E_RELATIVE_INFRONT_APPROACHING = 2,
        E_RELATIVE_INFRONT_SEPARATING  = 3,
        E_RELATIVE_UNKNOWN             = 4,
    };

    // DWARF BrnAICar.h:78. MINIMAL SLICE -- see file header.
    struct AICar
    {
        // ---- accessors the aggression bodies call (no storage) -----------------------------
        // The Vector3 getters use the sret ABI exactly as the X360 asm sets them up
        // (GetPosition(&out, car)). All are X360-attested separate TUs -> declare-only here.
        Vector3 GetPosition() const;          // X360 AICar::GetPosition       @0x8276B1F0
        Vector3 GetDirection() const;         // X360 AICar::GetDirection       @0x8276B488
        Vector3 GetUsefulDirection() const;   // X360 AICar::GetUsefulDirection @0x82770028
        Vector3 GetVelocity() const;          // X360 AICar::GetVelocity        @0x8276B570
        Vector3 GetVelocityDirection() const; // X360 0x8276FF48
        f32     GetSpeed() const;             // X360 AICar::GetSpeed           @0x82764D68
        bool    IsOnStartLine() const;        // X360 AICar::IsOnStartLine      @0x82764E68
        // GetRight is inlined on the X360 build (no standalone symbol) but IS a DWARF accessor
        // (BrnAICar.h:274) the aggression geometry helpers call. Declare-only; the per-TU cl /c
        // gate needs only the declaration. (Returns the car's world-space right vector.)
        Vector3 GetRight() const;

        // ---- the AICar leaf accessors/setters bodied in BrnAICar.cpp (this UNIT) -------------
        // The car's last on-track position (validity-asserted). X360 AICar::GetLastGoodPosition
        // @0x8276B640 -- a sret-returned copy of mLastGoodPosition.
        Vector3 GetLastGoodPosition() const;            // @0x8276B640

        // Store the car's per-frame behaviour, shifting the old one into mePreviousBehaviour and
        // resetting the behaviour timer. leBehaviour must be in [0, E_AI_BEHAVIOUR_COUNT).
        void SetBehaviour(EAIBehaviour leBehaviour);    // @0x82764DE0

        // Set whether this car is currently inside a junkyard (logs the transition).
        void SetIsInJunkyard(bool lbInJunkyard);        // @0x82764EC0

        // DWARF BrnAICar.h:589 / BrnAICar.cpp:2404. ARTIST keeps no out-of-line copy: OnModeStart @0x8277BD20 inlines it
        // (0x8277BF44..0x8277BF90, rw::math::vpu::Lerp over the per-personality KAF_MIN/MAX_AGGRESSION pair).
        f32 GetRankAggression(EPersonalityType lePersonalityType, f32 lfProgressionRankAsRatio) const;

        // Store the car's world-space right vector (validity- and unit-length-asserted). Header-inline (DWARF :1312's
        // assert names this header; ARTIST keeps one copy, 0x8276B7D0): the unit-length failure streams the components.
        void SetRight(Vector3 lRight)                   // @0x8276B7D0
        {
            CGS_ASSERT_AT(rw::math::vpu::IsValid(lRight), "RwMath::IsValid( lRight )", CGS_ARTIST_BRNAICAR_H_FILE, 1311);
            CGS_ASSERT_STREAM_AT(BrnMath::IsNormal(lRight),
                                 "Right is  (" << lRight.X().GetFloat() << "," << lRight.Y().GetFloat() << "," << lRight.Z().GetFloat() << "\n",
                                 CGS_ARTIST_BRNAICAR_H_FILE, 1312);
            mRight = lRight;
        }

        // Inlined-away getter (DWARF BrnAICar.h:547). Restored inline -> &mAggressiveness so the
        // bodies reach the speed-match knobs via the public Aggressiveness getters.
        Aggressiveness*       GetAggressiveness()       { return &mAggressiveness; }
        const Aggressiveness* GetAggressiveness() const { return &mAggressiveness; }

        // DWARF BrnAICar.h:476 (dump :550) `float32_t GetRandomNumber() const`: one [0,1) draw from
        // the ONE shared stream at .data 0x8300D5D0 that Construct / Reset re-seed. No X360 symbol:
        // the console inlines it into its ResetOnTrackManager callers (ResetAwayFromPlayer
        // 0x827841C0..0x82784220, ResetAheadFromSideTurnings 0x82790A60, the ScanForwardsAndAlong-
        // Junction hole 0x82785314). Bodied beside the stream in BrnAICar_Update.cpp.
        f32 GetRandomNumber() const;

        // ---- accessors the RaceBalancingManager (rubber-band) bodies call -------------------
        // All X360-attested separate TUs (or trivial inlined-away getters); declare-only here so
        // the manager .cpp compiles against named calls instead of raw `*(car+offset)` loads.
        // HasValidRoute(): X360 inlined as (mRoute.GetStatus() != E_STATUS_UNINITIALISED &&
        //   mRoute.GetNodeCount() > 0) -- reads Route::meStatus @+0x1408 and miNodeCount @+0x1400.
        // Header-inline (DWARF BrnAICar.h:262; PS3 lists it only among the unity CU's inline
        // instances, ARTIST has no copy and inlines it at every site, e.g. Update 0x827995D8).
        bool             HasValidRoute() const
        {
            return GetRoute()->GetStatus() != Route::E_STATUS_UNINITIALISED &&
                   GetRoute()->GetNodeCount() > 0;
        }
        // DWARF BrnAICar.h:265, header-inline (no ARTIST copy): IsFreeRoamingCarsRouteOld 0x8276FBF0..0x8276FC38 reads
        // HasValidRoute()'s two words and then miNodeCount > 1 (materialised bool, `cmpwi 1 ; bgt`).
        bool             HasRouteWithMoreThanOneNode() const
        {
            if (!HasValidRoute())
            {
                return false;
            }
            return GetRoute()->GetNodeCount() > 1;
        }
        // DWARF BrnAICar.h:170/:173/:176, header-inline (no out-of-line copy in ARTIST or DecFIGS):
        // AIDebugComponent::DrawResetOnTrackAISection 0x827671F8 re-zero-extends the u16 return
        // (`clrlwi r4, r11, 16`) before GetAISection(uint32_t).
        u16              GetResetOnTrackSectionIndex() const { return muResetOnTrackSectionIndex; }
        u8               GetResetOnTrackStartPortal() const { return muResetOnTrackStartPortal; }
        u8               GetResetOnTrackEndPortal() const { return muResetOnTrackEndPortal; }
        const RouteNode* GetNextRouteNode() const;           // DWARF BrnAICar.h:182 (Route::GetNode(miNextRouteNodeIndex), bounds-checked)
        s32              GetNextRouteNodeIndex() const { return miNextRouteNodeIndex; }  // DWARF BrnAICar.h:185 (== miNextRouteNodeIndex @+0x1524)
        f32              GetMaxPlayerSpeed() const;           // DWARF BrnAICar.h:287 (== mfMaxPlayerSpeed @+0x1504)
        s8               GetOpponentIndex() const { return miOpponentIndex; }            // DWARF BrnAICar.h:371 (== miOpponentIndex @+0x153A)
        bool             IsAheadOfPlayer() const;             // DWARF BrnAICar.h:332 (== mbIsAheadOfPlayer @+0x153B)
        // DWARF BrnAICar.h:272, no ARTIST copy (AIDriver::SetAICar stores +0x14C8 in line, 0x8279643C).
        void             SetState(EAICarState leState) { meCarState = leState; }
        f32              GetScheduleOffset(GraphType leGraphType) const { return mafScheduleOffsets[leGraphType]; }   // DWARF dump line 625, PS3 h:1361
        s32              GetProximityIndex() const { return miProximityIndex; }          // DWARF dump line 628
        bool             IsInJunkYard() const { return mbIsInJunkYard; }                 // DWARF (BrnWorldAIUnity call list)
        EAICarState      GetState() const { return meCarState; }                         // DWARF BrnAICar.h:275 (== meCarState @+0x14C8)
        f32              GetDistanceToCheckpoint() const { return mfDistanceToCheckpoint; }   // DWARF BrnAICar.h:346, header-inline (== mfDistanceToCheckpoint @+0x14F0; ExportCarData 0x8276EBF8 lfs)
        bool             IsInShortCut() const { return mbIsInShortcut; }                 // DWARF BrnAICar.h:128, header-inline (== mbIsInShortcut @+0x154C; ExportCarData 0x8276EC64 lbz)
        bool             IsPlayerCar() const { return mbIsPlayer; }                      // DWARF BrnAICar.h:326 (== mbIsPlayer @+0x1549)
        f32              GetBuzzFrequencyRatio() const { return mfBuzzFrequencyRatio; }   // mfBuzzFrequencyRatio @+0x1510 (DWARF :696); BuzzBy::ResetActiveList @0x82771C90 reads it (`lfs 0x1510(car)`)
        // DWARF BrnAICar.h:607, header-inline (no ARTIST copy): UpdateResetOnTrackSectionUsingCurrentSection stores +0x1551 in line
        // at 0x82786468 and 0x82786478.
        void             SetInResetPairSection(bool lbIsInResetPairSection) { mbIsInResetPairSection = lbIsInResetPairSection; }
        void             SetBuzzFrequencyRatio(f32 lfBuzzFrequencyRatio) { mfBuzzFrequencyRatio = lfBuzzFrequencyRatio; }   // DWARF BrnAICar.h:594, header-inline (no ARTIST copy; stfs 0x1510)

        // ---- the checkpoint hand-off AIModule::OnRaceCarReachedCheckpoint @0x8278A658 makes ----
        // (crash parity CC-10.) No X360 symbol for any of the three: the console inlines them
        // whole into 0x8278A658. The PS3 twin (DecFIGS @0x9CB6D4) inlines OnReachedCheckpoint and
        // IsOpponent from this header and calls InvalidateRoute out of line (@0x9B4DA8). Bodied in
        // BrnAICar_Update.cpp beside the other inlined-away members.
        // DWARF BrnAICar.h:367, defined in the header (no definition line in the BrnAICar.cpp dump,
        // no ARTIST copy; PS3 inlines it from here): AIModule::UpdateCarRoutes 0x82795710..0x82795730
        // and OnRaceCarReachedCheckpoint 0x8278A6B8..0x8278A6E8 inline the `lbz 0x153A != 0xFF` /
        // `lbz 0x1549 == 0` bool.
        bool IsOpponent() const { return miOpponentIndex != -1 && !mbIsPlayer; }
        void InvalidateRoute();                                                      // DWARF BrnAICar.h:388
        void ResetTimeInInvalidSection();                                            // DWARF BrnAICar.h:611, BrnAICar.cpp:352
        void ClearAllSectionData();                                                  // DWARF BrnAICar.cpp:367
        void IncrementRouteNodeIndex();                                              // DWARF BrnAICar.cpp:1263
        void SetUnderCarSectionIndex(u16 lu16UnderCarSectionIndex);                  // DWARF BrnAICar.cpp:1326
        void SetCurrentSectionIndex(u16 lu16CurrentCarSectionIndex);                 // DWARF BrnAICar.cpp:1342
        void OnReachedCheckpoint(s32 liCheckpointIndex, u16 luDestinationAISectionIndex);   // DWARF BrnAICar.h:507
        void OnFinishedMode(bool lbWinner);                                          // DWARF BrnAICar.cpp:556
        void OnRollingStart();                                                       // DWARF BrnAICar.cpp:505
        void OnModeEnd();                                                            // DWARF BrnAICar.cpp:586
        void SetCurrentlyDrivenByPlayer(bool lbSetDrivenByPlayer);                   // DWARF BrnAICar.cpp:2317
        void SetCarAssetAttribKey(u64 lKey) { mCarAssetAttribKey = lKey; }           // DWARF BrnAICar.h dump line 541
        void OnCrossedFinishLine(const AICar* lpPlayerCar);                          // DWARF BrnAICar.cpp:522
        // DWARF BrnAICar.h:447 / :454, header-inline (PS3 h:1229 and h:1242..:1247).
        void SetSpeedSelectionMethod(EAISpeedSelectionMethod leMethod) { meSpeedSelectionMethod = leMethod; }
        void SetRouteFindingStyle(ERouteFindingStyle leRouteFindingStyle)
        {
            InvalidateRoute();
            ++miRouteTimeStamp;
            meRouteFindingStyle = leRouteFindingStyle;
        }

        // ---- accessors the RaceBalancingDebugComponent (debug HUD) reads (its own TU) ----------
        // The car's embedded route (mRoute is at AICar+0; the X360 passes the AICar pointer straight
        // to Route::GetNode/GetNodeCount). Restored inline so the debug HUD reaches it by name.
        const Route* GetRoute() const { return &mRoute; }
        // ---- ADDITIVE (aiwave lane A7, 2026-09-03): the NON-const twin. Five AIModule event
        //      handlers INVALIDATE a car's route in place -- `stw 0, 0x1408(car)` (Route::meStatus)
        //      + `stw 0, 0x1400(car)` (Route::miNodeCount) -- and the console reaches them exactly
        //      as this does, through the AICar pointer (mRoute is at AICar+0):
        //        HandleManagementEvents REMOVE_CAR_FROM_MODE  @0x82798B94/0x82798B98
        //        HandleGameActions      SET_PLAYER_CAR_DRIVER @0x827925D0/0x827925D8 and
        //                                                      0x827925EC/0x827925F0
        //        OnModeEnd              @0x8277BB2C/0x8277BB30      (via the same two words)
        //        OnModeFinished         @0x8277B9F8/0x8277BA04
        //        OnRaceCarReachedFinish @0x8277B90C/0x8277B910
        //      Both overloads return the actual embedded route.
        Route* GetRoute() { return &mRoute; }
        // Distance the car is ahead of the player along the route (== mfDistanceAheadOfPlayer
        // @+0x14F8). The debug HUD prints it and uses the 80m threshold to label the active graph.
        f32 GetDistanceAheadOfPlayer() const { return mfDistanceAheadOfPlayer; }
        // Speed-matching read-out for the debug HUD. The X360 reads a sub-controller pointer at
        // AICar+0x14B0 (only meaningful while IN_RANGE) and, when its "is speed matching" flag is
        // set (+0x1D66 on the pointee), prints its matched speed (+0x1D18). Exposed as named
        // accessors here; the bodies (which perform the +0x14B0 deref) live in the AICar TU.
        // UNCERTAIN: the pointee type and the two field offsets are recovered from the debug-HUD asm
        // only (not cross-checked against the owning class); see open questions.
        bool IsSpeedMatching() const;                         // X360: car+0x14B0 -> [+0x1D66] (IN_RANGE only)
        f32  GetSpeedMatchSpeed() const;                      // X360: car+0x14B0 -> [+0x1D18]

        // ---- accessors the speed + route-progress core (BrnAICar.cpp, this UNIT) call -------
        // GetDecentSpeed @0x82766030 -- the "decent" floor speed for the car's current route-
        // finding style (a fraction of mfMaxPlayerSpeed). Bodied in BrnAICar.cpp.
        f32  GetDecentSpeed() const;                          // DWARF BrnAICar.h:575
        bool IsNearRaceFinish() const;                        // DWARF BrnAICar.h:578, BrnAICar.cpp:2416 (no ARTIST copy: inlined)
        // IsActive(): X360 inlined as (meCarState == IN_RANGE || meCarState == OUT_OF_RANGE).
        // Restored inline so the asserts in the speed/route funcs read true to the asm.
        bool IsActive() const
        {
            return meCarState == E_AI_CAR_STATE_IN_RANGE ||
                   meCarState == E_AI_CAR_STATE_OUT_OF_RANGE;
        }
        bool IsCrashing() const { return mbIsCrashing; }      // DWARF BrnAICar.h:302 (== mbIsCrashing @+0x1542)
        bool IsDrifting() { return mbIsDrifting; }            // DWARF BrnAICar.h dump line 406 (== mbIsDrifting @+0x1544)

        // ComputeDistanceToCheckpoint @ (separate TU; declare-only). Fills *lpfOutDistance with
        // this car's distance-to-checkpoint along the route; returns false when it cannot be
        // computed. UpdateRaceDistance consumes it.
        bool ComputeDistanceToCheckpoint(const AISectionsData* lpAISectionsData,
                                         const AICar* lpPlayerCar, f32* lpfOutDistance) const;

        // MoveToSectionOnRoute @ (separate TU; declare-only). True when the car can advance to
        // the given section on its current route. CheckForSectionChange drives it.
        bool MoveToSectionOnRoute(u16 luSectionIndex, const Route* lpRoute);

        // SetNextRouteNodeIndex @0x82764C48. Header-inline (the asserts name this header, lines 968 / 969): an index at or past
        // the node count streams "Trying to set <i> of <count>\n", a negative one asserts. The store is unconditional.
        void SetNextRouteNodeIndex(s32 liNodeIndex)
        {
            CGS_ASSERT_STREAM_AT(liNodeIndex < GetRoute()->GetNodeCount(),
                                 "Trying to set " << liNodeIndex << " of " << GetRoute()->GetNodeCount() << "\n",
                                 CGS_ARTIST_BRNAICAR_H_FILE, 968);
            CGS_ASSERT_AT(liNodeIndex >= 0, "liNextRouteNodeIndex >= 0", CGS_ARTIST_BRNAICAR_H_FILE, 969);
            miNextRouteNodeIndex = liNodeIndex;
        }

        // The route-finding sub-dispatchers UpdateRouteFinding fans out to (separate TUs).
        void UpdateRouteFindingFreeRoam(const AICar* lpPlayerCar);   // DWARF BrnAICar.h:118
        bool IsExtrapolatedRouteGettingOld();                        // DWARF BrnAICar.h:637
        bool IsRouteToChasedCarGettingOld();                         // DWARF BrnAICar.h:640, BrnAICar.cpp:1984 (no caller: not in ARTIST)

        // ---- accessors the RouteRequestManager (route-request brain) bodies call --------------
        // Sentinel for "no section". X360 compares the section indices to 0x7FFF
        // (BrnWorld::KI_INVALID_SECTION_INDEX -- named in the GenerateExtrapolated/
        // GenerateRouteFleeingRouteRequest assert strings).
        static const u16 KI_INVALID_SECTION_INDEX = 0x7FFF;

        // X360-inlined at every Generate* call: the best section, falling back to the
        // default section when the best is still the invalid sentinel. Reads
        // muBestSectionIndex @+0x1534 then muDefaultSectionIndex @+0x1532. DWARF (h:292, unity CU
        // dump) has no local: the member is tested and returned directly; with that shape
        // RouteRequestManager::Update bases its roster walk at +0x1534 as ARTIST does (0x82797FD4).
        u16 GetBestSectionIndex() const
        {
            if (muBestSectionIndex != KI_INVALID_SECTION_INDEX)
            {
                return muBestSectionIndex;
            }
            return muDefaultSectionIndex;
        }
        bool HasValidSection() const { return GetBestSectionIndex() != KI_INVALID_SECTION_INDEX; }   // DWARF h:634 / :886, inlined into NeedsNewRoute 0x82765F80

        // The destination section the route-request brain wrote (==muDestinationSectionIndex
        // @+0x1536; GenerateFreeRoamingDestination stores into it, the standard/alternative
        // builders read it back as the route's end section).
        u16  GetDestinationSectionIndex() const { return muDestinationSectionIndex; }
        // DWARF, header-inline (PS3 line BrnAICar.h:1298, from RouteMapDebugComponent::DrawCarsInMap; ARTIST 0x8278DB74).
        bool HasValidDestination() const { return muDestinationSectionIndex != KI_INVALID_SECTION_INDEX; }
        void SetDestinationSectionIndex(u16 luSection) { muDestinationSectionIndex = luSection; }

        s32  GetRaceCarIndex() const { return miRaceCarIndex; }       // +0x14C4
        // DWARF BrnAICar.h:278 -- the SAME member under its DWARF name (:676
        // `EGlobalRaceCarIndex meGlobalRaceCarIndex`). AIModule::HandleManagementEvents
        // compares AIDriver::GetGlobalRaceCarIndex() against the event's slot with it.
        EGlobalRaceCarIndex GetGlobalRaceCarIndex() const
        {
            return static_cast<EGlobalRaceCarIndex>(miRaceCarIndex);
        }

        // Per-frame route-request decision flags (read directly by the X360 builders).
        bool WantsAlternativeRoute() const   { return mbWantsAlternativeRoute; }   // +0x153F
        bool ForceStandardRoute() const      { return mbForceStandardRoute; }      // +0x1548
        bool HasBlockCheckpoints() const     { return mbHasBlockCheckpoints; }     // +0x153D
        bool UseAIShortcuts() const          { return mbUseAIShortcuts; }          // +0x153E
        bool UseChosenDistanceFunction() const { return mbUseChosenDistanceFunction; } // +0x1550

        // Inlined-away discriminators the route-request brain reads directly.
        ERouteFindingStyle GetRouteFindingStyle() const { return meRouteFindingStyle; }   // +0x14C0
        // DWARF BrnAICar.h:510 / :513 / :516 / :519 / :522 / :525, defined at BrnAICar.cpp:2199..:2233.
        bool               IsInMarkedMan() const;
        bool               IsInRoadRage() const;
        bool               IsInPursuit() const;
        bool               IsInRace() const;
        bool               IsInFreeRoam() const;
        bool               IsInAggressiveGameMode() const;
        bool               IsDrivenByPlayer() const     { return mbIsDrivenByPlayer; }     // +0x154A
        s32                GetCurrentCheckpoint() const  { return miCurrentCheckpoint; }    // +0x1520

        // X360 AICar::NeedsNewRoute @0x82765F80 (called from RouteRequestManager::Update): true
        // when this car's route is stale and a fresh request must be issued. Bodied in
        // BrnAICar.cpp (this UNIT).
        bool NeedsNewRoute() const;

        // ---- the speed + route-progress core itself (bodied in BrnAICar.cpp, this UNIT) ------
        // Per-frame desired target speed (mode-dependent); restores the rubber-band call.
        f32  CalcDesiredSpeed(const RaceBalancingManager* lpRaceBalancingManager,
                              AISectionsData* lpAISectionsData, const AICar* lpPlayerCar);   // @0x82796078
        f32  CalcPersonalitySpeed(const AICar* lpPlayerCar);                                 // @0x8276F610
        f32  CalcRoadRageSpeed(const AICar* lpPlayerCar);                                    // @0x8276F8A0

        void UpdateRaceDistance(const AISectionsData* lpAISectionsData,
                                const AICar* lpPlayerCar, f32 lfTimeStep);                   // @0x8278AEB8
        void UpdateRelativePositionToPlayer(const AICar* lpPlayerCar);                       // @0x8276FA88

        void UpdateRoute(const Route* lpRoute, const AISectionsData* lpAISectionsData);      // @0x8276F2C8
        void UpdateRouteFinding(f32 lfTimeStep, const AICar* lpPlayerCar);                   // @0x8278ADB8
        void UpdateRouteFindingRace(f32 lfTimeStep, const AICar* lpPlayerCar);               // @0x82765E08

        void CheckForSectionChange(f32 lfTimeStep, AISectionsData* lpAISectionsData,
                                   const Route* lpRoute);                                    // @0x8277BFD0
        bool CurrentSectionIsOK();                                                           // @0x82765D18
        u16  GetSectionIndexOfLastSectionInRoute() const;                                    // @0x8276B710

        // ---- the per-car AI brain tick + the module-facing writers (BrnAICar_Update.cpp) -----
        // DWARF BrnAICar.h:95. X360 @0x82798F68: Update(this=r3, r4=RBM, f1=dt, r5=<float skip>,
        // r6=player, r7=sections, r8=route, r9=lbIsOnline). See the partfile for the callee order.
        void Update(const RaceBalancingManager* lpRaceBalancingManager, f32 lfTimeStep,
                    const AICar* lpPlayerCar, AISectionsData* lpAISectionsData,
                    const Route* lpRoute, bool lbIsOnline);                                  // @0x82798F68
        // DWARF BrnAICar.h:86 `void Construct(EGlobalRaceCarIndex)`. X360 @0x82792620 (NO IDA
        // export -- named only through AIModule::Construct's xrefs_from; body recovered from
        // image.bin). AIModule::Construct runs it once per car, 0x827951BC..0x827951F8:
        // `GetAICar(i)` then `AICar::Construct(car, i)`. THE ONE-TIME SEED THAT TELLS A CAR
        // WHICH GLOBAL SLOT IT IS (miRaceCarIndex @+0x14C4 == DWARF meGlobalRaceCarIndex :676).
        void Construct(EGlobalRaceCarIndex leGlobalRaceCarIndex);                           // @0x82792620 (DWARF :86)
        void Reset(EPersonalityType lePersonalityType, bool lbKeepTransform);               // @0x82792800 (DWARF :100)
        void UpdateShortcut(AISectionsData* lpAISectionsData);                              // @0x82765D70 (DWARF :104)
        void UpdatePositionOutOfRange(f32 lfTimeStep, AISectionsData* lpAISectionsData);    // @0x8276F060 (DWARF :202)
        // DWARF :225. X360 @0x82792A18: r4=sections, r5=&transform, v1=velocity, f1=speed,
        // r7=under-car section (r6 is the float skip slot), r8..r10 + 6 stack slots = the bools
        // in this order (asm store order 0x1541/0x1542/0x1543/0x1547/0x1549/0x154A/0x1544/0x1545/0x1546).
        void UpdateInRangeData(AISectionsData* lpAISectionsData, const Matrix44Affine& lrTransform,
                               Vector3 lVelocity, f32 lfSpeed, u16 luUnderCarSectionIndex,
                               bool lbIsInAir, bool lbIsCrashing, bool lbIsInShowtime,
                               bool lbIsOnStartLine, bool lbIsPlayer, bool lbIsDrivenByPlayer,
                               bool lbIsDrifting, bool lbIsTouchingRaceCar, bool lbIsTouchingPlayer);
        void UpdateResetOnTrackSection(EResetSpeedType leResetSpeedType, u16 luResetOnTrackSectionIndex,
                                       u8 luStartPortal, u8 luEndPortal);                  // @0x82765EA0 (DWARF :232)
        void UpdateOutOfRangeData(Vector3 lPosition, Vector3 lAtVector, u16 luSectionIndex,
                                  u8 luNumberOfMedalsToUnlock);                             // @0x8276F398 (DWARF :240)
        void SetDriver(AIDriver* lpDriver);                                                 // @0x8276EF20 (DWARF :125)
        // DWARF :131, PS3 h:829..:831: a car has a driver only while it is in range (HandleManagementEvents 0x82798AB0..0x82798B28).
        AIDriver* GetDriver() const
        {
            if (meCarState == E_AI_CAR_STATE_IN_RANGE)
            {
                return mpDriver;
            }

            return NULL;
        }
        // @0x8276B2C0 (DWARF :532): header-inline, the asserts name this header (847 / 848).
        void SetDirection(Vector3 lDirection)
        {
            CGS_ASSERT_AT(rw::math::vpu::IsValid(lDirection), "RwMath::IsValid( lDirection )", CGS_ARTIST_BRNAICAR_H_FILE, 847);
            CGS_ASSERT_STREAM_AT(BrnMath::IsNormal(lDirection),
                                 "Diretion is  (" << lDirection.X().GetFloat() << "," << lDirection.Y().GetFloat() << "," << lDirection.Z().GetFloat() << "\n",
                                 CGS_ARTIST_BRNAICAR_H_FILE, 848);
            mDirection = lDirection;
        }
        // DWARF BrnAICar.h:245 `void SetTransform(Vector3, Vector3)`, header-inline: UpdateResetOnTrackManager
        // (0x8279AD14..0x8279AD84, 0x8279ADF0..) loads both vectors before the mPosition store.
        void SetTransform(Vector3 lPosition, Vector3 lDirection)
        {
            mPosition = lPosition;
            SetDirection(lDirection);
        }
        f32  GetCurrentNodeY(AISectionsData* lpAISectionsData);                             // @0x8276EFD8 (DWARF :379)
        void OnModeStart(EAISpeedSelectionMethod leSpeedSelectionMethod, s32 liOpponentIndex,
                         ERouteFindingStyle leRouteFindingStyle, bool lbCanDeviateFromRoute,
                         bool lbCanUseAIShortcuts, u16 luDestinationSectionIndex,
                         f32 lfProgressionRankAsRatio);                                    // @0x8277BD20 (DWARF :398)
        void OnModeStartRacing();                                                           // @0x82765C50 (DWARF :401)
        void SetRoadRageMadness(f32 lfMadness);                                             // @0x8276ECB0 (DWARF :556)
        bool IsFreeRoamingCarsRouteOld();                                                   // @0x8276FBD0 (DWARF :631)
        void CheckForFreeRoamSwapToPursuit();                                               // @0x8276EE68 (DWARF :646)
        bool IsInAir() const      { return mbIsInAir; }                                     // DWARF :299
        bool IsInShowtime() const { return mbIsInShowtime; }                                // DWARF :305
        f32  GetDesiredSpeed() const { return mfSpeedOutOfRange; }                          // DWARF :284 (== mfDesiredSpeed @+0x14E8)
        f32  GetDistanceToPlayer() const { return mfBuzzDistanceToPlayer; }                 // DWARF :290 (== mfDistanceToPlayer @+0x1508)
        // DWARF BrnAICar.h:427 `bool PlaceOnTrackRequested(float32_t*, Vector3&, Vector3&)`, header-inline: ARTIST has no
        // copy. AIModule::UpdateDrivers inlines it at 0x8279B35C..0x8279B38C: test mbPlaceOnTrackRequested (+0x153C), then
        // read the speed (+0x150C) and the two vectors (+0x1490 / +0x14A0), clear the flag, and materialise the bool.
        bool PlaceOnTrackRequested(f32* lpfResetSpeed, Vector3& lResetPosition, Vector3& lResetDirection)
        {
            if (mbPlaceOnTrackRequested)
            {
                *lpfResetSpeed   = mfPlaceOnTrackSpeed;
                lResetPosition   = mPlaceOnTrackPosition;
                lResetDirection  = mPlaceOnTrackDirection;
                mbPlaceOnTrackRequested = false;
                return true;
            }
            return false;
        }

        // ---- storage (declaration order == layout order; pinned by _AssertLayout below) -----
        Route mRoute;                   // DecFIGS :653; ARTIST +0 .. +0x140B

        Aggressiveness mAggressiveness;                 // +0x140C (5132)

        Vector3 mPosition;                              // +0x1430 (5168) DWARF :657 -- GetPosition @0x8276B1F0 / Update / UpdateInRangeData (row 3 of the transform)
        Vector3 mDirection;                             // +0x1440 (5184) DWARF :658 -- GetDirection @0x8276B488 / SetDirection @0x8276B2C0
        Vector3 mRight;                                 // +0x1450 (5200) car world-space right vector (SetRight @0x8276B7D0 stores here; DWARF mUnitRight :659)
        Vector3 mLastGoodPosition;                      // +0x1460 (5216) last on-track position (GetLastGoodPosition @0x8276B640)
        Vector3 mVelocity;                              // +0x1470 (5232) world-space velocity (GetVelocity @0x8276B570)
        Vector3 mLastRoutePosition;                     // +0x1480 (5248) DWARF :664 -- UpdateRoute snapshots mPosition here; route-age tests measure from it
        Vector3 mPlaceOnTrackPosition;                  // +0x1490 (5264) DWARF :666
        Vector3 mPlaceOnTrackDirection;                 // +0x14A0 (5280) DWARF :667
        AIDriver* mpDriver;                              // +0x14B0: ARTIST SetDriver stores here
        EAIBehaviour meBehaviour;                       // +0x14B4 (5300) (==1 ROLLING_START -> INACTIVE-mode skip in CalcDesiredSpeed)
        EAIBehaviour mePreviousBehaviour;               // +0x14B8 (5304) prior behaviour (SetBehaviour shifts meBehaviour into here)
        s32 meSpeedSelectionMethod;                     // +0x14BC (5308) EAISpeedSelectionMethod -- CalcDesiredSpeed switch
        ERouteFindingStyle meRouteFindingStyle;         // +0x14C0 (5312)
        s32 miRaceCarIndex;                             // +0x14C4 (5316) DWARF meGlobalRaceCarIndex :676 -- the car's OWN global slot; AICar::Construct @0x82792620 stores its argument here (`stw r28,0x14C4`), and every route request / driver bind / management-event assert is keyed by it
        EAICarState meCarState;                         // +0x14C8 (5320)
        EPersonalityType mePersonalityType;             // +0x14CC (5324) DWARF :678 -- Reset stores its argument; indexes the base-aggression table
        EResetSpeedType meResetSpeedType;               // +0x14D0 (5328) DWARF :679 -- UpdateResetOnTrackSection stores; Reset -> E_RESET_SPEED_TYPE_COUNT (20)
        ELocationRelativeToPlayer meRelativeLocation;   // +0x14D4 (5332)
        u64 mCarAssetAttribKey;                         // +0x14D8 (5336) DWARF :682 (Attribute::Key, 64-bit) -- SetDriver `ld r4,0x14D8` -> burnoutcarasset key
        f32 mfBehaviourTimer;                           // +0x14E0 (5344) per-behaviour timer (SetBehaviour @0x82764DE0 resets it to 0)
        f32 mfSpeedInRange;                             // +0x14E4 (5348) cached speed while IN_RANGE     (GetSpeed @0x82764D68)
        f32 mfSpeedOutOfRange;                          // +0x14E8 (5352) cached speed while OUT_OF_RANGE  (GetSpeed @0x82764D68)
        f32 mfRouteTimer;                               // +0x14EC (5356) DWARF :687
        f32 mfDistanceToCheckpoint;                     // +0x14F0 (5360) DWARF :688
        f32 mfWrongWayTime;                             // +0x14F4 (5364) DWARF :689
        f32 mfDistanceAheadOfPlayer;                    // +0x14F8 (5368) DWARF :690
        f32 mfRaceTimer;                                // +0x14FC (5372) DWARF :691
        f32 mfAlternativeRouteTimer;                    // +0x1500 (5376) DWARF :692
        f32 mfMaxPlayerSpeed;                           // +0x1504 (5380) DWARF :693
        f32 mfBuzzDistanceToPlayer;                     // +0x1508 (5384) DWARF mfDistanceToPlayer :694 -- Update writes |mPosition - playerPos| (BuzzBy AICarCanBuzz >=200 / BuzzOccured <=30)
        f32 mfPlaceOnTrackSpeed;                        // +0x150C (5388) DWARF :695
        f32 mfBuzzFrequencyRatio;                       // +0x1510 (5392) DWARF :696 -- UpdateOutOfRangeData: min(1, sectionSpeed/130)
        f32 mfTimeInInvalidSection;                     // +0x1514 (5396) DWARF :697
        f32 mafScheduleOffsets[E_GRAPH_TYPE_COUNT];      // +0x1518 (5400) DWARF :698 -- Update passes &mafScheduleOffsets[0] to CalculateScheduleOffset
        s32 miCurrentCheckpoint;                        // +0x1520 (5408) DWARF :700
        s32 miNextRouteNodeIndex;                       // +0x1524 (5412) DWARF :701
        s32 miRouteTimeStamp;                           // +0x1528 (5416) DWARF :702
        s32 miProximityIndex;                           // +0x152C (5420) DWARF :703
        u16 muResetOnTrackSectionIndex;                 // +0x1530 (5424) DWARF :706 -- UpdateResetOnTrackSection stores; Reset -> 0x7FFF
        u16 muDefaultSectionIndex;                      // +0x1532 (5426) -- best-section fallback (muCurrentSectionIndex)
        u16 muBestSectionIndex;                         // +0x1534 (5428) -- 0x7FFF == invalid (muUnderCarSectionIndex)
        u16 muDestinationSectionIndex;                  // +0x1536 (5430) -- route end / free-roam target
        u8 muResetOnTrackStartPortal;                   // +0x1538 (5432) DWARF :712 -- Reset -> 0 (stb r30 @0x827928AC)
        u8 muResetOnTrackEndPortal;                     // +0x1539 (5433) DWARF :713 -- Reset -> 1 (stb r9 @0x827928B0)
        s8 miOpponentIndex;                             // +0x153A (5434) DWARF :714
        bool mbIsAheadOfPlayer;                         // +0x153B (5435) DWARF :715
        bool mbPlaceOnTrackRequested;                   // +0x153C (5436) DWARF :716 -- Reset clears
        bool mbHasBlockCheckpoints;                     // +0x153D (5437) DWARF mbUseBlockSections :717 -- block current-checkpoint sections
        bool mbUseAIShortcuts;                          // +0x153E (5438) DWARF mbCanUseAIShortcuts :718 -- request quality: allow AI shortcuts
        bool mbWantsAlternativeRoute;                   // +0x153F (5439) DWARF mbCanDeviateFromRoute :719 -- race: take a different line
        bool mbSectionChangedFlag;                      // +0x1540 (5440) DWARF :720
        bool mbIsInAir;                                 // +0x1541 (5441) DWARF :721 -- UpdateInRangeData stores; Update's last-good-position gate
        bool mbIsCrashing;                              // +0x1542 (5442)
        bool mbIsInShowtime;                            // +0x1543 (5443) DWARF :723
        bool mbIsDrifting;                              // +0x1544 (5444) DWARF :724
        bool mbIsTouchingRaceCar;                       // +0x1545 (5445) DWARF :725
        bool mbIsTouchingPlayer;                        // +0x1546 (5446)
        bool mbIsOnStartLine;                           // +0x1547 (5447) IsOnStartLine @0x82764E68 returns this
        bool mbForceStandardRoute;                      // +0x1548 (5448) DWARF mbIsStartingRace :728 -- override alternative with standard
        bool mbIsPlayer;                                // +0x1549 (5449)
        bool mbIsDrivenByPlayer;                        // +0x154A (5450)
        bool mbIsInGameMode;                            // +0x154B (5451) DWARF :731 -- UpdateRaceDistance schedule gate
        bool mbIsInShortcut;                            // +0x154C (5452) DWARF :732
        bool mbRouteRequested;                          // +0x154D (5453) DWARF :733 -- "a fresh route is needed"
        bool mbIsInMasterRoute;                         // +0x154E (5454) DWARF :734
        bool mbIsInJunkYard;                            // +0x154F (5455) SetIsInJunkyard @0x82764EC0 stores here
        bool mbUseChosenDistanceFunction;               // +0x1550 (5456) DWARF mbIsOnline :736 -- Update stores its lbIsOnline argument here
        bool mbIsInResetPairSection;                    // +0x1551 (5457) DWARF :737 (the console's last member; object tail-padded to 0x1560)

    private:
        // offsetof-on-private would need a member-function context, but every touched member is
        // public here, so the asserts live at namespace scope below. This function only documents
        // the contract; it is never called.
        static void _AssertLayout();
    };

    // HasValidRoute (DWARF BrnAICar.h:262) is header-inline: see BrnAICar.h.

    // ==================================================================================
    // GetPosition @0x8276B1F0 / GetDirection @0x8276B488 / GetRight @0x8276B998
    //
    // The sret transform accessors. Each runs the per-lane rw::math::vpu::IsValid NaN test on
    // the stored vector, asserts, (direction/right also assert BrnMath::IsNormal) and copies the
    // vector into the return slot. GetRight has no IDA export; its body was disassembled from
    // image.bin (0x8276B998..0x8276BA7C) and is the exact twin of GetDirection over mUnitRight
    // (assert strings @0x820C5C20 / @0x820C5C00, BrnAICar.h:1320 / :1321).
    // ==================================================================================

    inline Vector3 AICar::GetPosition() const
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(mPosition), "Invalid car position", CGS_ARTIST_BRNAICAR_H_FILE, 839);
        return mPosition;
    }

    inline Vector3 AICar::GetDirection() const
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(mDirection), "Invalid car direction", CGS_ARTIST_BRNAICAR_H_FILE, 856);
        CGS_ASSERT_AT(BrnMath::IsNormal(mDirection), "BrnMath::IsNormal( mDirection )", CGS_ARTIST_BRNAICAR_H_FILE, 857);
        return mDirection;
    }

    // ==================================================================================
    // GetVelocity @0x8276B570
    //
    // The car's world-space velocity (mVelocity @+0x1470), validity-asserted. The X360 body is
    // the inlined sret accessor: it runs the per-lane rw::math::vpu::IsValid NaN check, asserts
    // "Invalid velocity", then copies the stored vector into the return slot.
    // ==================================================================================

    inline Vector3 AICar::GetVelocity() const
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(mVelocity), "Invalid velocity", CGS_ARTIST_BRNAICAR_H_FILE, 865);
        return mVelocity;
    }

    // ==================================================================================
    // GetLastGoodPosition @0x8276B640
    //
    // The car's last known on-track position (mLastGoodPosition @+0x1460), validity-asserted.
    // Same inlined sret-accessor shape as GetVelocity, asserting "Invalid car last good position".
    // ==================================================================================

    inline Vector3 AICar::GetLastGoodPosition() const
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(mLastGoodPosition), "Invalid car last good position", CGS_ARTIST_BRNAICAR_H_FILE, 872);
        return mLastGoodPosition;
    }

    // ==================================================================================
    // GetSectionIndexOfLastSectionInRoute @0x8276B710
    //
    // The AI-section index of the route's final node (the checkpoint section). Asserts the car
    // has a valid, non-empty route, then reads node[count-1].muSectionIndex via Route::GetNode.
    // ==================================================================================

    inline u16 AICar::GetSectionIndexOfLastSectionInRoute() const
    {
        const Route* lpThisRoute = GetRoute();

        CGS_ASSERT_AT(HasValidRoute(), "HasValidRoute()", CGS_ARTIST_BRNAICAR_H_FILE, 978);
        CGS_ASSERT_AT(lpThisRoute->GetNodeCount() > 0, "mRoute.GetNodeCount() > 0", CGS_ARTIST_BRNAICAR_H_FILE, 979);

        return lpThisRoute->GetNode(lpThisRoute->GetNodeCount() - 1)->GetSectionIndex();
    }

    inline const RouteNode* AICar::GetNextRouteNode() const
    {
        if (miNextRouteNodeIndex < 0 || miNextRouteNodeIndex >= GetRoute()->GetNodeCount())
        {
            return 0;
        }
        return GetRoute()->GetNode(miNextRouteNodeIndex);
    }

    // ==================================================================================
    // GetSpeed @0x82764D68
    //
    // The car's current speed. IN_RANGE reads the cached in-range speed; OUT_OF_RANGE reads the
    // cached out-of-range speed (asserting it really is one of those two states). The X360 asm
    // tests meCarState @+0x14C8: ==0 (IN_RANGE) -> mfSpeedInRange @+0x14E4; otherwise it asserts
    // the state is 1 (OUT_OF_RANGE) and returns mfSpeedOutOfRange @+0x14E8.
    // ==================================================================================

    inline f32 AICar::GetSpeed() const
    {
        if (meCarState == E_AI_CAR_STATE_IN_RANGE)
            return mfSpeedInRange;

        CGS_ASSERT_AT(meCarState == E_AI_CAR_STATE_OUT_OF_RANGE,
            "AI car in bad state", CGS_ARTIST_BRNAICAR_H_FILE, 1105 /* ARTIST 0x82764DB0 */);
        return mfSpeedOutOfRange;
    }

    inline f32  AICar::GetMaxPlayerSpeed() const { return mfMaxPlayerSpeed; }

    inline bool AICar::IsAheadOfPlayer() const   { return mbIsAheadOfPlayer; }

    // ==================================================================================
    // SetBehaviour @0x82764DE0
    //
    // Sets the car's per-frame behaviour. Asserts the value is in range, shifts the current
    // behaviour into mePreviousBehaviour, stores the new one, and resets the per-behaviour timer
    // (mfBehaviourTimer @+0x14E0) to 0. (X360 stores meBehaviour @+0x14B4 and the previous one
    // @+0x14B8; the cleared float is flt_82001CC0 == 0.0f.)
    // ==================================================================================

    inline void AICar::SetBehaviour(EAIBehaviour leBehaviour)
    {
        CGS_ASSERT_AT(leBehaviour >= 0,
            "leBehaviour >= 0", CGS_ARTIST_BRNAICAR_H_FILE, 1193 /* ARTIST 0x82764E0C */);
        CGS_ASSERT_AT(leBehaviour < E_AI_BEHAVIOUR_COUNT,
            "leBehaviour < E_AI_BEHAVIOUR_COUNT", CGS_ARTIST_BRNAICAR_H_FILE, 1194 /* ARTIST 0x82764E30 */);


        mePreviousBehaviour = meBehaviour;
        meBehaviour         = leBehaviour;
        mfBehaviourTimer    = 0.0f;
    }

    // ==================================================================================
    // IsOnStartLine @0x82764E68
    //
    // Whether the car is sitting on the start line (mbIsOnStartLine @+0x1547). Asserts the car is
    // not in the INACTIVE state first (meCarState @+0x14C8 != 2).
    // ==================================================================================

    inline bool AICar::IsOnStartLine() const
    {
        CGS_ASSERT_AT(meCarState != E_AI_CAR_STATE_INACTIVE,
            "GetState() != E_AI_CAR_STATE_INACTIVE", CGS_ARTIST_BRNAICAR_H_FILE, 1272 /* ARTIST 0x82764E90 */);

        return mbIsOnStartLine;
    }

    inline Vector3 AICar::GetRight() const
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(mRight), "RwMath::IsValid( mUnitRight )", CGS_ARTIST_BRNAICAR_H_FILE, 1320);       // ARTIST 0x8276BA28
        CGS_ASSERT_AT(BrnMath::IsNormal(mRight), "BrnMath::IsNormal( mUnitRight )", CGS_ARTIST_BRNAICAR_H_FILE, 1321); // ARTIST 0x8276BA58
        return mRight;
    }

    // ==================================================================================
    // SetIsInJunkyard @0x82764EC0
    //
    // Records whether the car is currently inside a junkyard (mbIsInJunkYard @+0x154F) and logs
    // the transition through the debug-print stream, gated by the message filter. The log line is
    // prefixed "<AI> Player -> " / "<AI> AI -> " depending on mbIsPlayer @+0x1549, then either
    // "In junkyard\n" or "Exit junkyard\n".
    // ==================================================================================

    inline void AICar::SetIsInJunkyard(bool lbIsInJunkYard)
    {
        if (mbIsPlayer)                                                      // 0x82764ED8
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << "<AI> Player -> ";
            }
        }
        else
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << "<AI> AI -> ";
            }
        }

        if (lbIsInJunkYard)                                                  // 0x82764F24
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << "<AI> In junkyard\n";
            }
        }
        else
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << "<AI> Exit junkyard\n";
            }
        }

        mbIsInJunkYard = lbIsInJunkYard;
    }

    // DWARF BrnAICar.h:507. The car passed checkpoint liCheckpointIndex: drop the route so the
    // route-request brain plans the next leg, aim at the next checkpoint's AI section, advance the
    // checkpoint cursor, forget the old distance, and block checkpoint sections only in a race.

    inline void AICar::OnReachedCheckpoint(s32 liCheckpointIndex, u16 luDestinationAISectionIndex)
    {
        miCurrentCheckpoint       = liCheckpointIndex + 1;                   // PS3 h:1442, 0x8278A6CC stw 0x1520
        muDestinationSectionIndex = luDestinationAISectionIndex;             // h:1443, 0x8278A6C8 sth 0x1536
        mbHasBlockCheckpoints     = IsInRace();                              // h:1444, 0x8278A6D0 stb 0x153D
        mfDistanceToCheckpoint    = BrnWorld::KF_INVALID_DISTANCE;           // h:1445, 0x8278A6C0 stfs flt_82F302F4, 0x14F0
    }

    // Pin every touched offset -- the compile gate fails if the slice ever drifts.
    CGS_STATIC_ASSERT((offsetof(AICar, mAggressiveness)      == 0x140C), "AICar::mAggressiveness @ +0x140C");
    CGS_STATIC_ASSERT((offsetof(AICar, mRight)               == 0x1450), "AICar::mRight @ +0x1450");
    CGS_STATIC_ASSERT((offsetof(AICar, mLastGoodPosition)    == 0x1460), "AICar::mLastGoodPosition @ +0x1460");
    CGS_STATIC_ASSERT((offsetof(AICar, mVelocity)            == 0x1470), "AICar::mVelocity @ +0x1470");
    CGS_STATIC_ASSERT((offsetof(AICar, meBehaviour)          == 0x14B4), "AICar::meBehaviour @ +0x14B4");
    CGS_STATIC_ASSERT((offsetof(AICar, mePreviousBehaviour)  == 0x14B8), "AICar::mePreviousBehaviour @ +0x14B8");
    CGS_STATIC_ASSERT((offsetof(AICar, mfBehaviourTimer)     == 0x14E0), "AICar::mfBehaviourTimer @ +0x14E0");
    CGS_STATIC_ASSERT((offsetof(AICar, mfSpeedInRange)       == 0x14E4), "AICar::mfSpeedInRange @ +0x14E4");
    CGS_STATIC_ASSERT((offsetof(AICar, mfSpeedOutOfRange)    == 0x14E8), "AICar::mfSpeedOutOfRange @ +0x14E8");
    CGS_STATIC_ASSERT((offsetof(AICar, mbIsOnStartLine)      == 0x1547), "AICar::mbIsOnStartLine @ +0x1547");
    CGS_STATIC_ASSERT((offsetof(AICar, mbIsInJunkYard)       == 0x154F), "AICar::mbIsInJunkYard @ +0x154F");
    CGS_STATIC_ASSERT((offsetof(AICar, meSpeedSelectionMethod) == 0x14BC), "AICar::meSpeedSelectionMethod @ +0x14BC");
    CGS_STATIC_ASSERT((offsetof(AICar, meRouteFindingStyle)  == 0x14C0), "AICar::meRouteFindingStyle @ +0x14C0");
    CGS_STATIC_ASSERT((offsetof(AICar, miRaceCarIndex)       == 0x14C4), "AICar::miRaceCarIndex @ +0x14C4");
    CGS_STATIC_ASSERT((offsetof(AICar, meCarState)           == 0x14C8), "AICar::meCarState @ +0x14C8");
    CGS_STATIC_ASSERT((offsetof(AICar, meRelativeLocation)   == 0x14D4), "AICar::meRelativeLocation @ +0x14D4");
    CGS_STATIC_ASSERT((offsetof(AICar, mfRouteTimer)         == 0x14EC), "AICar::mfRouteTimer @ +0x14EC");
    CGS_STATIC_ASSERT((offsetof(AICar, mfDistanceToCheckpoint) == 0x14F0), "AICar::mfDistanceToCheckpoint @ +0x14F0");
    CGS_STATIC_ASSERT((offsetof(AICar, mfWrongWayTime)       == 0x14F4), "AICar::mfWrongWayTime @ +0x14F4");
    CGS_STATIC_ASSERT((offsetof(AICar, mfDistanceAheadOfPlayer) == 0x14F8), "AICar::mfDistanceAheadOfPlayer @ +0x14F8");
    CGS_STATIC_ASSERT((offsetof(AICar, mfRaceTimer)          == 0x14FC), "AICar::mfRaceTimer @ +0x14FC");
    CGS_STATIC_ASSERT((offsetof(AICar, mfAlternativeRouteTimer) == 0x1500), "AICar::mfAlternativeRouteTimer @ +0x1500");
    CGS_STATIC_ASSERT((offsetof(AICar, mfMaxPlayerSpeed)     == 0x1504), "AICar::mfMaxPlayerSpeed @ +0x1504");
    CGS_STATIC_ASSERT((offsetof(AICar, mfTimeInInvalidSection) == 0x1514), "AICar::mfTimeInInvalidSection @ +0x1514");
    CGS_STATIC_ASSERT((offsetof(AICar, miCurrentCheckpoint)  == 0x1520), "AICar::miCurrentCheckpoint @ +0x1520");
    CGS_STATIC_ASSERT((offsetof(AICar, miNextRouteNodeIndex) == 0x1524), "AICar::miNextRouteNodeIndex @ +0x1524");
    CGS_STATIC_ASSERT((offsetof(AICar, miRouteTimeStamp)     == 0x1528), "AICar::miRouteTimeStamp @ +0x1528");
    CGS_STATIC_ASSERT((offsetof(AICar, miProximityIndex)     == 0x152C), "AICar::miProximityIndex @ +0x152C");
    CGS_STATIC_ASSERT((offsetof(AICar, muDefaultSectionIndex) == 0x1532), "AICar::muDefaultSectionIndex @ +0x1532");
    CGS_STATIC_ASSERT((offsetof(AICar, muBestSectionIndex)   == 0x1534), "AICar::muBestSectionIndex @ +0x1534");
    CGS_STATIC_ASSERT((offsetof(AICar, muDestinationSectionIndex) == 0x1536), "AICar::muDestinationSectionIndex @ +0x1536");
    CGS_STATIC_ASSERT((offsetof(AICar, miOpponentIndex)      == 0x153A), "AICar::miOpponentIndex @ +0x153A");
    CGS_STATIC_ASSERT((offsetof(AICar, mbIsAheadOfPlayer)    == 0x153B), "AICar::mbIsAheadOfPlayer @ +0x153B");
    CGS_STATIC_ASSERT((offsetof(AICar, mbHasBlockCheckpoints) == 0x153D), "AICar::mbHasBlockCheckpoints @ +0x153D");
    CGS_STATIC_ASSERT((offsetof(AICar, mbUseAIShortcuts)     == 0x153E), "AICar::mbUseAIShortcuts @ +0x153E");
    CGS_STATIC_ASSERT((offsetof(AICar, mbWantsAlternativeRoute) == 0x153F), "AICar::mbWantsAlternativeRoute @ +0x153F");
    CGS_STATIC_ASSERT((offsetof(AICar, mbIsCrashing)         == 0x1542), "AICar::mbIsCrashing @ +0x1542");
    CGS_STATIC_ASSERT((offsetof(AICar, mbIsTouchingPlayer)   == 0x1546), "AICar::mbIsTouchingPlayer @ +0x1546");
    CGS_STATIC_ASSERT((offsetof(AICar, mbForceStandardRoute) == 0x1548), "AICar::mbForceStandardRoute @ +0x1548");
    CGS_STATIC_ASSERT((offsetof(AICar, mbIsPlayer)           == 0x1549), "AICar::mbIsPlayer @ +0x1549");
    CGS_STATIC_ASSERT((offsetof(AICar, mbIsDrivenByPlayer)   == 0x154A), "AICar::mbIsDrivenByPlayer @ +0x154A");
    CGS_STATIC_ASSERT((offsetof(AICar, mbIsInGameMode)       == 0x154B), "AICar::mbIsInGameMode @ +0x154B");
    CGS_STATIC_ASSERT((offsetof(AICar, mbRouteRequested)     == 0x154D), "AICar::mbRouteRequested @ +0x154D");
    CGS_STATIC_ASSERT((offsetof(AICar, mbIsInMasterRoute)    == 0x154E), "AICar::mbIsInMasterRoute @ +0x154E");
    CGS_STATIC_ASSERT((offsetof(AICar, mbUseChosenDistanceFunction) == 0x1550), "AICar::mbUseChosenDistanceFunction @ +0x1550");
    // -- AICar::Update wave (2026-09-03) carve pins --
    CGS_STATIC_ASSERT((offsetof(AICar, mPosition)            == 0x1430), "AICar::mPosition @ +0x1430");
    CGS_STATIC_ASSERT((offsetof(AICar, mDirection)           == 0x1440), "AICar::mDirection @ +0x1440");
    CGS_STATIC_ASSERT((offsetof(AICar, mLastRoutePosition)   == 0x1480), "AICar::mLastRoutePosition @ +0x1480");
    CGS_STATIC_ASSERT((offsetof(AICar, mPlaceOnTrackPosition) == 0x1490), "AICar::mPlaceOnTrackPosition @ +0x1490");
    CGS_STATIC_ASSERT((offsetof(AICar, mPlaceOnTrackDirection) == 0x14A0), "AICar::mPlaceOnTrackDirection @ +0x14A0");
    CGS_STATIC_ASSERT((offsetof(AICar, mePersonalityType)    == 0x14CC), "AICar::mePersonalityType @ +0x14CC");
    CGS_STATIC_ASSERT((offsetof(AICar, meResetSpeedType)     == 0x14D0), "AICar::meResetSpeedType @ +0x14D0");
    CGS_STATIC_ASSERT((offsetof(AICar, mCarAssetAttribKey)   == 0x14D8), "AICar::mCarAssetAttribKey @ +0x14D8");
    CGS_STATIC_ASSERT((offsetof(AICar, mfBuzzDistanceToPlayer) == 0x1508), "AICar::mfBuzzDistanceToPlayer @ +0x1508");
    CGS_STATIC_ASSERT((offsetof(AICar, mfPlaceOnTrackSpeed)  == 0x150C), "AICar::mfPlaceOnTrackSpeed @ +0x150C");
    CGS_STATIC_ASSERT((offsetof(AICar, mfBuzzFrequencyRatio) == 0x1510), "AICar::mfBuzzFrequencyRatio @ +0x1510");
    CGS_STATIC_ASSERT((offsetof(AICar, mafScheduleOffsets)    == 0x1518), "AICar::mafScheduleOffsets @ +0x1518");
    CGS_STATIC_ASSERT((offsetof(AICar, muResetOnTrackSectionIndex) == 0x1530), "AICar::muResetOnTrackSectionIndex @ +0x1530");
    CGS_STATIC_ASSERT((offsetof(AICar, muResetOnTrackStartPortal) == 0x1538), "AICar::muResetOnTrackStartPortal @ +0x1538");
    CGS_STATIC_ASSERT((offsetof(AICar, muResetOnTrackEndPortal) == 0x1539), "AICar::muResetOnTrackEndPortal @ +0x1539");
    CGS_STATIC_ASSERT((offsetof(AICar, mbPlaceOnTrackRequested) == 0x153C), "AICar::mbPlaceOnTrackRequested @ +0x153C");
    CGS_STATIC_ASSERT((offsetof(AICar, mbSectionChangedFlag) == 0x1540), "AICar::mbSectionChangedFlag @ +0x1540");
    CGS_STATIC_ASSERT((offsetof(AICar, mbIsInAir)            == 0x1541), "AICar::mbIsInAir @ +0x1541");
    CGS_STATIC_ASSERT((offsetof(AICar, mbIsInShowtime)       == 0x1543), "AICar::mbIsInShowtime @ +0x1543");
    CGS_STATIC_ASSERT((offsetof(AICar, mbIsDrifting)         == 0x1544), "AICar::mbIsDrifting @ +0x1544");
    CGS_STATIC_ASSERT((offsetof(AICar, mbIsTouchingRaceCar)  == 0x1545), "AICar::mbIsTouchingRaceCar @ +0x1545");
    CGS_STATIC_ASSERT((offsetof(AICar, mbIsInResetPairSection) == 0x1551), "AICar::mbIsInResetPairSection @ +0x1551");

    CGS_STATIC_ASSERT((offsetof(AICar, mpDriver) == 0x14B0), "AICar::mpDriver @ +0x14B0");
    CGS_STATIC_ASSERT((sizeof(AICar) == 0x1560), "AICar stride: the console bakes 5472 into GetAICar");
}
