// ============================================================================
// GameSource/Game/GameBridgeWorldToGui.cpp -- the world -> GUI bridge family
// (the DWARF/PS3 home of these bodies; the PS3 unity asserts bake
// "GameSource/Unity/../Game/GameBridgeWorldToGui.cpp").
//
//   BrnGameModule::BridgeWorldToGui            @0x823EDD50  (PS3 0x11E564-region)
//   BrnGameModule::BridgeWorldVehicleDataToGui @0x823E5768  (PS3 named 0x318A18)
//   BrnGameModule::BridgeWorldTrafficAndPropDataToGui @0x823E5560 (crash parity FX-FLOW, G10-D9 caller)
//   BrnGameModule::BridgeWorldImpactInformationToGui  @0x823E6A80
//   BrnGameModule::BridgeWorldRouteInformationToGui   (the sat-nav route reply, GUI 211)
//
// PARTIAL SLICE (boost-bar 206 wave, 2026-08-25). The console's per-frame
// vehicle-data bridge posts, in order: the player-crashing state-change event (377), the
// engine-state change event (379), then -- gated on IsPlayerCarActive() -- the
// player-index pair (376), the BOOST INFO record (206), the race-car-state derived
// speed/heat/scrape family, and further route/traffic/impact legs in the sibling
// sub-bridges. THIS slice reproduces the whole gate + the boost-info post (the HUD
// boost bar's ONLY producer); every other post is FLAG-deferred below at its exact
// console seat, so later waves land them in place.
//
// PS3-vs-X360 event-id note: the PS3 build posts this record as id 204 with the
// PS3's 32-byte GuiEventBoostInfo; the X360 (this target) posts id 206 with the
// 28-byte X360-ordered record -- the same +2 id divergence the overlay events
// carry. The PC GuiEventBoostInfo is the X360 shape, and AddGuiEvent<T> derives
// id/size from the type (GetEventType() == 206, sizeof == 28).
// ============================================================================
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Game/GameBridgeWorldToGui.cpp"
#include "GameSource/Game/BrnGameModule.hpp"

#include "GameShared/GameClasses/Core/CgsAssert.h"           // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Gui/CgsGuiModule.h"         // CgsGui::GuiModule::AddGuiEvent
#include "GameShared/GameClasses/Development/CgsStrStream.h" // StrStream (streamed assert messages)
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"              // BrnGui::GuiEventBoostInfo (event 206)
#include "GameSource/Gui/Events/BrnGuiCrashEvents.h"
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"      // CgsCore::KF_MPS_TO_MPH
#include "GameSource/World/BrnWorldModuleIO.h"               // BrnWorldIO::UpdateOutputBuffer
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // the active-car interface + BoostOutputInfo
#include "GameSource/Gui/BrnGuiRaceCarInfoEvent.h"           // GuiRaceCarInfoEvent (207, the mRaceCarInfo SoA feed)
// (GuiPlayerEngineEvent, 379 -- the ignition latch -- comes in with BrnGuiEventTypeDefs.h,
//  pulled in above via BrnGuiRaceCarInfoEvent.h/BrnGuiEventTypeDefs.h. ⛔ Do NOT include
//  GameSource/Gui/BrnGuiDemangledEventTypes.h here: it collides with
//  BrnNetworkPlayerImageRenderer.h over a PRE-EXISTING duplicate definition of
//  BrnGui::GuiEventNetworkPlayerImage -- see the note in the wave log.)
#include "GameSource/GameState/ModeManager/BrnModeManager.h"  // ModeManager::IsInProgress / GetScoringSystem
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"                // ScoringSystem::GetCrashScorer
#include "GameSource/GameState/ModeManager/Scoring/BrnCrashModeScoringRecentCrash.h"  // CrashModeScoring::DealWithRemovedTraffic
#include <cmath>                                             // sqrtf (the icon heading derivation)
#include "SDKs/XboxMath/XMVectorACos.h"                       // XboxMath::XMVectorACos (X360 0x821F0980)
#include "GameSource/World/AI/Route/BrnRouteMapModuleIO.h"     // RouteResponse / RouteResponseQueue / E_OWNER_GUI
#include "GameSource/World/AI/Route/BrnRoute.h"                // Route / RouteNode
#include "GameSource/Gui/SatNav/BrnGuiTracker.h"               // GuiTracker::RecEvent / RouteInformation

namespace BrnGame
{
namespace
{
    // The PS3 unity build's baked assert path for this TU.
#define CGS_ARTIST_ASSERT_FILE "..\\..\\..\\GameSource\\Game/GameBridgeWorldToGui.cpp"
}

// ============================================================================
// BridgeWorldVehicleDataToGui @0x823E5768 (DWARF GameBridgeWorldToGui.cpp:228) -- what the front end shows of the cars:
// the player's crash, engine, boost and speed, then the sat nav's icons and the race car list.
// ============================================================================
void BrnGameModule::BridgeWorldVehicleDataToGui(
        CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput,
        const BrnWorldIO::UpdateOutputBuffer* lpWorldOutputBuffer)
{
    using BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface;
    using BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface;
    using BrnGui::GuiEventUpdateSatNav;

    const RCEntityActiveRaceCarOutputInterface* lpActiveVehicleInterface = lpWorldOutputBuffer->GetActiveRaceCarOutputInterface();
    CGS_ASSERT_STREAM_AT(lpActiveVehicleInterface, "Invalid active vehicle interface in BrnGameModule::BridgeWorldVehicleDataToGui",
                         CGS_ARTIST_FILE, 243);

    // Showtime has its own crash bar.
    static bool lbWasPlayerCarCrashing = false;   // 0x82FAEB91
    bool lbIsPlayerCarCrashing = lpActiveVehicleInterface->IsPlayerCarCrashing() & !mGameStateModule.GetModeManager()->IsShowtimeGameMode();
    if (lbIsPlayerCarCrashing != lbWasPlayerCarCrashing)
    {
        BrnGui::GuiPlayerCrashingStateChangeEvent lChangeCrashingStateEvent;
        if (lbIsPlayerCarCrashing)
        {
            lChangeCrashingStateEvent.meCurrentState = BrnGui::GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_START_CRASHED;
        }
        else
        {
            lChangeCrashingStateEvent.meCurrentState = BrnGui::GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_LEAVE_CRASHED;
        }
        mGuiModule.AddGuiEvent(lChangeCrashingStateEvent, lpGuiInput);

        lbWasPlayerCarCrashing = lbIsPlayerCarCrashing;
    }

    if (lpActiveVehicleInterface->IsThePlayerDrivableFromCrash()
        && lpWorldOutputBuffer->GetActiveRaceCarOutputInterface()->GetCanDriveAwayFromCrash())
    {
        BrnGui::GuiPlayerDrivableFromCrash lGuiPlayerDrivableFromCrash;
        mGuiModule.AddGuiEvent(lGuiPlayerDrivableFromCrash, lpGuiInput);
    }

    static BrnWorld::RaceCarEntityModuleIO::EActiveRaceCarEngineState lseLastEngineState =
        BrnWorld::RaceCarEntityModuleIO::E_ACTIVE_RACE_CAR_ENGINE_STATE_COUNT;   // 0x82F241F8
    if (lpActiveVehicleInterface->GetPlayerEngineState() != lseLastEngineState)
    {
        // The constant stands first: ARTIST holds the 2 in a register from here on (0x823E5934) and subtracts it (0x823E5944, 0x823E5960).
        bool lbWasOnLastFrame = BrnWorld::RaceCarEntityModuleIO::E_ACTIVE_RACE_CAR_ENGINE_STATE_RUNNING == lseLastEngineState;
        bool lbIsOnThisFrame =
            BrnWorld::RaceCarEntityModuleIO::E_ACTIVE_RACE_CAR_ENGINE_STATE_RUNNING == lpActiveVehicleInterface->GetPlayerEngineState();
        if (lbIsOnThisFrame != lbWasOnLastFrame)
        {
            BrnGui::GuiPlayerEngineEvent lEngineStateChangeEvent;
            if (lbIsOnThisFrame)
            {
                lEngineStateChangeEvent.meNewEngineState = BrnGui::GuiPlayerEngineEvent::E_ENGINE_ON;
            }
            else
            {
                lEngineStateChangeEvent.meNewEngineState = BrnGui::GuiPlayerEngineEvent::E_ENGINE_OFF;
            }
            mGuiModule.AddGuiEvent(lEngineStateChangeEvent, lpGuiInput);
        }
        lseLastEngineState = lpActiveVehicleInterface->GetPlayerEngineState();
    }

    if (lpWorldOutputBuffer->GetActiveRaceCarOutputInterface()->IsPlayerCarActive())
    {
        EActiveRaceCarIndex lePlayerActiveRaceCarIndex = lpWorldOutputBuffer->GetPlayerActiveRaceCarIndex();
        CGS_ASSERT_AT(lePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                      "lePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 316);
        EGlobalRaceCarIndex lePlayerGlobalRaceCarIndex = lpWorldOutputBuffer->GetPlayerGlobalRaceCarIndex();
        CGS_ASSERT_AT(lePlayerGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT,
                      "lePlayerGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 319);

        BrnGui::GuiPlayerRaceCarIdEvent lRaceCarIdEvent;
        lRaceCarIdEvent.mePlayerActiveRaceCarIndex = lePlayerActiveRaceCarIndex;
        lRaceCarIdEvent.mePlayerGlobalRaceCarIndex = lePlayerGlobalRaceCarIndex;
        mGuiModule.AddGuiEvent(lRaceCarIdEvent, lpGuiInput);

        const BrnWorld::RaceCarEntityModuleIO::BoostOutputInfo* lpBoostOutputInfo =
            lpWorldOutputBuffer->GetActiveRaceCarOutputInterface()->GetBoostOutputInfoN(lePlayerActiveRaceCarIndex);
        CGS_ASSERT_STREAM_AT(lpBoostOutputInfo, "Invalid Boost Info struct in BrnGameModule::BridgeWorldVehicleDataToGui",
                             CGS_ARTIST_FILE, 328);

        BrnGui::GuiEventBoostInfo lBoostOutputInfo;
        lBoostOutputInfo.mfMaxBoost              = lpBoostOutputInfo->mfMaxBoost;
        lBoostOutputInfo.mbIsInAir               = lpBoostOutputInfo->mbIsInAir;
        lBoostOutputInfo.mbIsOncoming            = lpBoostOutputInfo->mbIsOncoming;
        lBoostOutputInfo.mbIsDrifting            = lpBoostOutputInfo->mbIsDrifting;
        lBoostOutputInfo.mbNearMiss              = lpBoostOutputInfo->mbNearMiss;
        lBoostOutputInfo.mbIsChainedMode         = lpBoostOutputInfo->mbIsBlueMode;
        lBoostOutputInfo.mfBoostAmount           = lpBoostOutputInfo->mfBoostAmount;
        lBoostOutputInfo.mbIsBoosting            = lpBoostOutputInfo->mbIsBoosting;
        lBoostOutputInfo.mbIsTailgating          = lpBoostOutputInfo->mbIsTailgating;
        lBoostOutputInfo.mbWasChainJustCompleted = lpBoostOutputInfo->mbWasChainJustCompleted;
        lBoostOutputInfo.muNumChained            = lpBoostOutputInfo->muNumChained;
        lBoostOutputInfo.mbAllowedToBoost        = lpBoostOutputInfo->mbAllowedToBoost;
        lBoostOutputInfo.meBoostType             = lpBoostOutputInfo->meBoostType;
        lBoostOutputInfo.mbBoostIsFull           = lpBoostOutputInfo->mbBoostIsFull;
        if (mGameStateModule.GetModeManager()->IsShowtimeGameMode())
        {
            // 1.0f: 0x82001C98.
            lBoostOutputInfo.mbAllowedToBoost &= !mGameStateModule.GetModeManager()->GetScoringSystem()->GetCrashScorer()->HasCrashModeEnded(1.0f);
            lBoostOutputInfo.mbBoostIsFull = true;
        }
        mGuiModule.AddGuiEvent(lBoostOutputInfo, lpGuiInput);

        const BrnPhysics::Vehicle::RaceCarState* lpPlayerRaceCarState = lpActiveVehicleInterface->GetRaceCarState(lePlayerActiveRaceCarIndex);
        CGS_ASSERT_STREAM_AT(lpPlayerRaceCarState, "Invalid race car state in BrnGameModule::BridgeWorldToGui", CGS_ARTIST_FILE, 359);

        BrnGui::GuiEventUpdateHud lUpdateHudMessage;
        lUpdateHudMessage.miPlayerMPH  = static_cast<s32>(lpPlayerRaceCarState->mfSpeedMPH);
        lUpdateHudMessage.miPlayerRPM  = static_cast<s32>(lpPlayerRaceCarState->mfRPM);
        lUpdateHudMessage.miPlayerGear = lpPlayerRaceCarState->mi8Gear;
        mGuiModule.AddGuiEvent(lUpdateHudMessage, lpGuiInput);

        if (lpActiveVehicleInterface->IsPlayerWrecked())
        {
            BrnGui::GuiEventPlayerWrecked lGuiPlayerWreckedEvent;
            mGuiModule.AddGuiEvent(lGuiPlayerWreckedEvent, lpGuiInput);
        }

        GuiEventUpdateSatNav lUpdateSatNavMessage;
        lUpdateSatNavMessage.miNumIcons = 0;

        const RCEntityGlobalRaceCarOutputInterface* lpGlobalRaceCarOutput = lpWorldOutputBuffer->GetRaceCarGlobalOutputInterface();
        CGS_ASSERT_AT(lpGlobalRaceCarOutput, "lpGlobalRaceCarOutput", CGS_ARTIST_FILE, 410);

        s32 liBit = lpGlobalRaceCarOutput->GetGlobalRaceCarBitArray().GetFirstNonZeroBit();
        while (liBit != -1 && lUpdateSatNavMessage.miNumIcons < GuiEventUpdateSatNav::KI_MAX_SAT_NAV_ICONS)
        {
            GuiEventUpdateSatNav::SatNavIconInfo* lpIcon = &lUpdateSatNavMessage.maIconInfo[lUpdateSatNavMessage.miNumIcons];
            EGlobalRaceCarIndex leGlobalRaceCarIndex = static_cast<EGlobalRaceCarIndex>(liBit);
            Vector3 lFlatPlayerAt;

            lpIcon->SetIconType(GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_RIVAL);
            lpIcon->mv3Position = lpGlobalRaceCarOutput->GetRaceCarPosition(leGlobalRaceCarIndex);
            lpIcon->mfSpeedMph = lpGlobalRaceCarOutput->GetRaceCarSpeed(leGlobalRaceCarIndex) * CgsCore::KF_MPS_TO_MPH;
            lpIcon->SetCounty(lpGlobalRaceCarOutput->GetWorldRegion(leGlobalRaceCarIndex).GetCounty());
            lpIcon->SetDistrict(lpGlobalRaceCarOutput->GetWorldRegion(leGlobalRaceCarIndex).GetDistrict());

            // The icon turns with the car's heading on the map.
            lFlatPlayerAt = lpGlobalRaceCarOutput->GetRaceCarAt(leGlobalRaceCarIndex);
            lFlatPlayerAt.SetY(0.0f);
            lFlatPlayerAt = rw::math::vpu::Normalize(lFlatPlayerAt);
            if (rw::math::vpu::IsValid(lFlatPlayerAt))
            {
                lpIcon->mfRotation = rw::math::vpu::AngleBetweenVectors(rw::math::vpu::GetVector3_ZAxis(), lFlatPlayerAt,
                                                     rw::math::vpu::GetVector3_YAxis()).GetFloat();
            }
            else
            {
                lpIcon->mfRotation = 0.0f;
            }
            lpIcon->mbIsHiddenDriveThru = false;
            lpIcon->SetActiveRaceCarIndex(lpGlobalRaceCarOutput->GetActiveRaceCarIndex(leGlobalRaceCarIndex));

            if (lpGlobalRaceCarOutput->IsPlayer(leGlobalRaceCarIndex))
            {
                lpIcon->SetIconType(GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_PLAYER_CAR);
            }
            else if (lpGlobalRaceCarOutput->IsRivalAI(leGlobalRaceCarIndex))
            {
                lpIcon->SetIconType(GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_RIVAL);
                lpIcon->mCgsId = lpGlobalRaceCarOutput->GetCarModelId(leGlobalRaceCarIndex);
            }
            else if (lpGlobalRaceCarOutput->IsNetwork(leGlobalRaceCarIndex))
            {
                lpIcon->SetIconType(GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL);
                lpIcon->mCgsId = lpGlobalRaceCarOutput->GetCarModelId(leGlobalRaceCarIndex);
            }
            else
            {
                CGS_ASSERT_AT(false, "Unknown car type", CGS_ARTIST_FILE, 466);
            }
            CGS_ASSERT_AT(!rw::math::vpu::IsNaN(rw::math::vpu::VecFloat(lpIcon->mfRotation)), "!RwMath::IsNaN( lpIcon->mfRotation )",
                          CGS_ARTIST_FILE, 469);

            ++lUpdateSatNavMessage.miNumIcons;
            liBit = lpGlobalRaceCarOutput->GetGlobalRaceCarBitArray().GetNextNonZeroBit(liBit);
        }

        if (GuiEventUpdateSatNav::msbForceWorstCase)
        {
            lUpdateSatNavMessage.DoWorstCase();
        }
        mGuiModule.AddGuiEvent(lUpdateSatNavMessage, lpGuiInput);

        BrnGui::GuiRaceCarInfoEvent lRaceCarInfoEvent;
        lRaceCarInfoEvent.Construct();
        EActiveRaceCarIndex leCurrentActiveCarIndex;
        liBit = lpGlobalRaceCarOutput->GetGlobalRaceCarBitArray().GetFirstNonZeroBit();
        while (liBit != -1 && lRaceCarInfoEvent.miCarUsedCount < E_ACTIVE_RACE_CAR_INDEX_COUNT)
        {
            EGlobalRaceCarIndex leGlobalRaceCarIndex = static_cast<EGlobalRaceCarIndex>(liBit);
            leCurrentActiveCarIndex = lpGlobalRaceCarOutput->GetActiveRaceCarIndex(leGlobalRaceCarIndex);
            CGS_ASSERT_AT(leCurrentActiveCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                          "leCurrentActiveCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 499);
            if (leCurrentActiveCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
            {
                const RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface = lpWorldOutputBuffer->GetActiveRaceCarOutputInterface();

                lRaceCarInfoEvent.mav3CarPositions[leCurrentActiveCarIndex] = lpGlobalRaceCarOutput->GetRaceCarPosition(leGlobalRaceCarIndex);
                lRaceCarInfoEvent.mauRivalID[leCurrentActiveCarIndex]       = lpGlobalRaceCarOutput->GetRivalId(leGlobalRaceCarIndex);
                lRaceCarInfoEvent.mabIsInRange[leCurrentActiveCarIndex]     = lpGlobalRaceCarOutput->IsInRange(leGlobalRaceCarIndex);
                lRaceCarInfoEvent.mabCarsUsed[leCurrentActiveCarIndex]      = true;
                lRaceCarInfoEvent.mabConnecting[leCurrentActiveCarIndex]    = lpActiveRaceCarInterface->IsCarConnecting(leCurrentActiveCarIndex);
                lRaceCarInfoEvent.mabDisconnected[leCurrentActiveCarIndex]  = lpActiveRaceCarInterface->IsCarDisconnected(leCurrentActiveCarIndex);
                if (lpActiveRaceCarInterface->IsRaceCarActive(leCurrentActiveCarIndex))
                {
                    lRaceCarInfoEvent.mabIsCrashing[leCurrentActiveCarIndex] =
                        lpActiveRaceCarInterface->GetRaceCarState(leCurrentActiveCarIndex)->mbCrashing;
                }
                else
                {
                    lRaceCarInfoEvent.mabIsCrashing[leCurrentActiveCarIndex] = false;
                }
                ++lRaceCarInfoEvent.miCarUsedCount;
            }
            liBit = lpGlobalRaceCarOutput->GetGlobalRaceCarBitArray().GetNextNonZeroBit(liBit);
        }

        if (BrnGui::GuiRaceCarInfoEvent::msbForceWorstCase)
        {
            lRaceCarInfoEvent.DoWorstCase(lePlayerActiveRaceCarIndex, lpActiveVehicleInterface->GetPlayerDirection());
        }
        mGuiModule.AddGuiEvent(lRaceCarInfoEvent, lpGuiInput);
    }
}

// ============================================================================
// BridgeWorldToGui @0x823EDD50 -- the world -> GUI umbrella: the four sub-bridges
// + the collision-world request event.
// ============================================================================
void BrnGameModule::BridgeWorldToGui(
        CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInputBuffer,
        const BrnWorldIO::UpdateOutputBuffer* lpWorldOutputBuffer)
{
    BridgeWorldVehicleDataToGui(lpGuiInputBuffer, lpWorldOutputBuffer);              // 0x823EDD68
    BridgeWorldRouteInformationToGui(lpWorldOutputBuffer);

    BridgeWorldTrafficAndPropDataToGui(lpGuiInputBuffer, lpWorldOutputBuffer);       // 0x823EDD84
    BridgeWorldImpactInformationToGui(lpGuiInputBuffer, lpWorldOutputBuffer);        // 0x823EDD94

    // ARTIST823EDD98..EDE08: retain the original sequential status loads and
    // short-circuit branches, including its invalidating -> VALIDATED arm.
    BrnGui::GuiEventRequestCollisionWorldEvent lEvent;
    if (!lpWorldOutputBuffer->GetWorldEntityStatusInterface()->GetCollisionWorldInvalid()
        || lpWorldOutputBuffer->GetWorldEntityStatusInterface()->GetCollisionWorldInvalidating())
    {
        lEvent.meEventType = BrnGui::GuiEventRequestCollisionWorldEvent::E_COLLISON_WORLD_VALIDATED;
    }
    else if (lpWorldOutputBuffer->GetWorldEntityStatusInterface()->GetCollisionWorldInvalid()
        || lpWorldOutputBuffer->GetWorldEntityStatusInterface()->GetCollisionWorldValidating())
    {
        lEvent.meEventType = BrnGui::GuiEventRequestCollisionWorldEvent::E_COLLISON_WORLD_INVALIDATED;
    }
    else
    {
        return;
    }
    // ARTIST823DA230: the pointer overload preserves the explicit input-pointer
    // assertion and posts the complete four-byte event493 record.
    mGuiModule.AddGuiEvent(lEvent, lpGuiInputBuffer);
}

// ============================================================================
// BridgeWorldRouteInformationToGui -- the sat-nav route reply. Every route response the AI
// module's planner produced for the GUI (owner E_OWNER_GUI; the question was GuiTracker::Update's
// CalculateRoute, carried by ProcessGameEvents case 84 as action 50) becomes one 5136-byte route
// record handed straight to the GUI module's tracker: GuiTracker::RecEvent(record, 211, 5136).
// This is a direct call into the GUI module, not a GUI input event.
//
// Per response, in the console's order:
//   * the response is copied whole; one not owned by the GUI is skipped;
//   * record +0x1400 = the route's node count, +0x1404 = the response's event id (the leg the
//     tracker asked for), +0x1408 = the route's distance, or 0.0f when the route has no nodes;
//   * a route with no nodes posts nothing;
//   * the "More route segments than the gui can handle" assert (over 320 nodes) is non-gating;
//     Route::AddNode already stops at 320, so it cannot fire;
//   * each node becomes the lane {x, 0.0f, y, 0} (RouteNode::GetPositionWithZeroY: the planner's
//     2-D (x, y) is the world's (x, z));
//   * then RecEvent.
// The record is GuiTracker::RouteInformation, the layout RecEvent's case-211 arm reads.
// ============================================================================
namespace
{
    // The GUI event id RecEvent files a route record under.
    const s32 KI_GUI_EVENT_ROUTE_INFORMATION = 211;
}

void BrnGameModule::BridgeWorldRouteInformationToGui(const BrnWorldIO::UpdateOutputBuffer* lpWorldOutput)
{
    typedef BrnAI::RouteMapModuleIO::RouteResponse RouteResponse;

    const BrnAI::RouteMapModuleIO::RouteResponseQueue* lpRouteResponseOutput =
        lpWorldOutput->GetRouteResponseQueue();
    CGS_ASSERT_STREAM_AT(lpRouteResponseOutput != 0,
                         "Invalid route response queue in BrnGameModule::BridgeWorldToGui", CGS_ARTIST_FILE, 578);   // 0x823C0CC8

    BrnGui::GuiTracker* lpGuiTracker = mGuiModule.GetGuiTracker();
    CGS_ASSERT_STREAM_AT(lpGuiTracker != 0, "Invalid gui tracker", CGS_ARTIST_FILE, 581);   // 0x823C0D30

    const s32 liLength = lpRouteResponseOutput->GetLength();
    for (s32 liIndex = 0; liIndex < liLength; ++liIndex)
    {
        const RouteResponse lRouteReponse = lpRouteResponseOutput->GetEvent(liIndex);
        if (lRouteReponse.GetOwnerId() != BrnAI::RouteMapModuleIO::E_OWNER_GUI)
        {
            continue;
        }

        const BrnAI::Route* lpRoute = lRouteReponse.GetRoute();

        BrnGui::GuiTracker::RouteInformation lGuiRouteInfoEvent;
        lGuiRouteInfoEvent.miNumPoints     = lpRoute->GetNodeCount();
        lGuiRouteInfoEvent.miEventId       = static_cast<s32>(lRouteReponse.GetEventId());
        lGuiRouteInfoEvent.mfRouteDistance = lpRoute->GetDistance();

        if (lGuiRouteInfoEvent.miNumPoints <= 0)
        {
            continue;
        }

        CGS_ASSERT_STREAM_AT(lGuiRouteInfoEvent.miNumPoints <= static_cast<s32>(BrnGui::GuiTracker::KU_ROUTE_POINTS_PER_RECORD),
                             "More route segments than the gui can handle", CGS_ARTIST_FILE, 609);   // 0x823C0E04

        for (s32 liNodeIndex = 0; liNodeIndex < lGuiRouteInfoEvent.miNumPoints; ++liNodeIndex)
        {
            const BrnAI::RouteNode* lpRouteNode = lpRoute->GetNode(liNodeIndex);
            lGuiRouteInfoEvent.mav3Points[liNodeIndex] = lpRouteNode->GetPositionWithZeroY();
        }

        lpGuiTracker->RecEvent(reinterpret_cast<const CgsModule::Event*>(&lGuiRouteInfoEvent),
                               KI_GUI_EVENT_ROUTE_INFORMATION,
                               static_cast<s32>(sizeof(lGuiRouteInfoEvent)));   // console size 5136

    }
}

// ============================================================================
// BridgeWorldTrafficAndPropDataToGui @0x823E5560 (DWARF BrnGameModule.h:820; the PS3 unity build
// places it at GameBridgeWorldToGui.cpp:126..193) -- the world output's GUI event queue
// (VariableEventQueue<32768,16>) -> the GUI input, one arm per record the world posts there:
//
//   512  GuiEventTrafficPoolEmptied (1)   forwarded                    @0x823E5724..0x823E5738
//   208  GuiTrafficCarInfoEvent (656)     forwarded while the mode is in progress, else an
//                                         empty record (only its count word written)
//                                                                      @0x823E5640..0x823E569C
//   209  GuiRemovedTrafficEvent (56)      forwarded, then handed to
//                                         CrashModeScoring::DealWithRemovedTraffic @0x8232BF90
//                                         (its only caller)            @0x823E5618..0x823E5638
//   210  GuiOverheadSignInfoEvent (1040)  as 208                       @0x823E56A0..0x823E56FC
//   592  the X360-only 4-byte record WorldModule::BridgeRaceCarEntityInfoToOutput_PreScene posts
//        per flagged race car (its active race car index word, `stw r31` @0x827AF414; no PS3 /
//        DWARF record); forwarded                                      @0x823E5710..0x823E5738
//
// Every other id is left alone. The walk does not consume the queue (the world output buffer is
// this sub-step's, rebuilt by the next world update). "In progress" is the inlined
// ModeManager::IsInProgress (this+0x66A520 = the module's ModeManager: `lwz 0xD98` mpCurrentGameMode,
// null -> false, else `lwz 0x28` meCurrentState == 2); the scorer is this+0x66B2F0 = that
// ModeManager's ScoringSystem (+0xDB0) + 0x20, i.e. GetScoringSystem()->GetCrashScorer().
// The GUI pushes are AddGuiEvent<T> inlined to GetGuiEvents() (sub_8284F238, "Not locked for
// writing") + AddEvent(record, id, size) with the literal (id, size) pairs above.
// ============================================================================
void BrnGameModule::BridgeWorldTrafficAndPropDataToGui(
        CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput,
        const BrnWorldIO::UpdateOutputBuffer* lpWorldOutput)
{
    CGS_ASSERT_AT(lpGuiInput != 0, "lpGuiInput", CGS_ARTIST_FILE, 126);         // cpp:126 (`li r5, 0x7E` @0x823E5590)
    CGS_ASSERT_AT(lpWorldOutput != 0, "lpWorldOutput", CGS_ARTIST_FILE, 127);   // cpp:127 (`li r5, 0x7F` @0x823E55B4)

    const CgsModule::Event* lpEvent;   // DWARF :129
    s32                     liEventSize;   // DWARF :130
    s32                     liEventId   =      // DWARF :131
        lpWorldOutput->GetGuiEventQueue()->GetFirstEvent(&lpEvent, &liEventSize);

    while (lpEvent != 0)
    {
        switch (liEventId)
        {
            case 512:   // 0x200
            {
                const BrnGui::GuiEventTrafficPoolEmptied* lpTrafficPoolEmptiedEvent =   // DWARF :141
                    reinterpret_cast<const BrnGui::GuiEventTrafficPoolEmptied*>(lpEvent);
                lpGuiInput->GetGuiEvents()->AddGuiEvent(*lpTrafficPoolEmptiedEvent);
                break;
            }

            case 208:   // 0xD0
            {
                const bool lbInProgress = mGameStateModule.GetModeManager()->IsInProgress();
                if (lbInProgress)
                {
                    const BrnGui::GuiTrafficCarInfoEvent* lpTrafficCarInfoEvent =   // DWARF :153
                        reinterpret_cast<const BrnGui::GuiTrafficCarInfoEvent*>(lpEvent);
                    lpGuiInput->GetGuiEvents()->AddGuiEvent(*lpTrafficCarInfoEvent);
                }
                else
                {
                    BrnGui::GuiTrafficCarInfoEvent lEmptyEvent;   // DWARF :160
                    lEmptyEvent.Construct();
                    lpGuiInput->GetGuiEvents()->AddGuiEvent(lEmptyEvent);
                }
                break;
            }

            case 209:   // 0xD1
            {
                const BrnGui::GuiRemovedTrafficEvent* lpRemovedTrafficEvent =   // DWARF :171
                    reinterpret_cast<const BrnGui::GuiRemovedTrafficEvent*>(lpEvent);
                lpGuiInput->GetGuiEvents()->AddGuiEvent(*lpRemovedTrafficEvent);

                BrnGameState::CrashModeScoring* const lpCrashScorer =
                    mGameStateModule.GetModeManager()->GetScoringSystem()->GetCrashScorer();
                lpCrashScorer->DealWithRemovedTraffic(lpRemovedTrafficEvent);
                break;
            }

            case 210:   // 0xD2
            {
                const bool lbInProgress = mGameStateModule.GetModeManager()->IsInProgress();
                if (lbInProgress)
                {
                    const BrnGui::GuiOverheadSignInfoEvent* lpOverheadSignInfoEvent =   // DWARF :186
                        reinterpret_cast<const BrnGui::GuiOverheadSignInfoEvent*>(lpEvent);
                    lpGuiInput->GetGuiEvents()->AddGuiEvent(*lpOverheadSignInfoEvent);
                }
                else
                {
                    BrnGui::GuiOverheadSignInfoEvent lEmptyEvent;   // DWARF :193
                    lEmptyEvent.mVisibleOverheadSignArray.Construct();
                    lpGuiInput->GetGuiEvents()->AddGuiEvent(lEmptyEvent);
                }
                break;
            }

            case 592:   // 0x250 -- X360-only; the one active race car index word
                lpGuiInput->GetGuiEvents()->AddGuiEvent(lpEvent, 592, 4);   // `li r6, 4 ; li r5, 0x250`
                break;

            default:
                break;
        }

        liEventId = lpWorldOutput->GetGuiEventQueue()->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
    }
}

// ============================================================================
// BridgeWorldImpactInformationToGui @0x823E6A80 -- the rival-impact hint feed.
//
// Walks the world output buffer's game-event queue (VariableEventQueue<1536,16>, the same
// queue GameStateModule::ProcessGameEvents consumes) and forwards every id-31 record --
// BrnWorldIO's VehicleImpactEvent {meImpactType, meAggressorActiveRaceCarIndex,
// meVictimActiveRaceCarIndex} -- to the GUI as GuiImpactEvent (365, 12 bytes): the three
// words are copied verbatim (`v10[0..2] = i[0..2]`) and AddGuiEvent<GuiImpactEvent> posts
// them. This is the ONLY producer of 365 in the image; BoostMessageManager::RecvEvent turns
// it into the TRADING PAINT / NUDGE / SLAM / SHUNT hint above the boost bar and
// HudMessageAnalyzer::HandleImpact @0x824F2E48 guards the type in (0, 9).
// Non-consuming: the console reads the queue here and leaves it for the game-state module
// (and its Clear), exactly as the tree's other readers of this queue do.
// ============================================================================
void BrnGameModule::BridgeWorldImpactInformationToGui(
        CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput,
        const BrnWorldIO::UpdateOutputBuffer* lpWorldOutput)
{
    const BrnWorldIO::UpdateOutputBuffer::GameEventQueue* lpGameEventQueue =
        lpWorldOutput->GetGameEventQueue();

    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventId = lpGameEventQueue->GetFirstEvent(&lpEvent, &liEventSize);

    while (lpEvent != 0)
    {
        if (liEventId == BrnGameState::GameStateModuleIO::E_EVENT_VEHICLE_IMPACT)
        {
            // ARTIST 0x823E6AC8..0x823E6AE8 copies the typed impact payload.
            const BrnGameState::GameStateModuleIO::VehicleImpactEvent* lpImpactEvent =
                static_cast<const BrnGameState::GameStateModuleIO::VehicleImpactEvent*>(lpEvent);
            BrnGui::GuiImpactEvent lGuiEvent;
            lGuiEvent.meAggressorActiveRaceCarIndex = static_cast<EActiveRaceCarIndex>(lpImpactEvent->meAggressorActiveRaceCarIndex);
            lGuiEvent.meVictimActiveRaceCarIndex = static_cast<EActiveRaceCarIndex>(lpImpactEvent->meVictimActiveRaceCarIndex);
            lGuiEvent.meImpactType = static_cast<BrnPhysics::Vehicle::EImpactType>(lpImpactEvent->meImpactType);
            mGuiModule.AddGuiEvent(lGuiEvent, lpGuiInput);
        }
        liEventId = lpGameEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
    }
}

} // namespace BrnGame

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_ASSERT_FILE
