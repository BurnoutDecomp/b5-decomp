// ===================================================================================
// BrnGui::SelectRoutes -- out-of-line bodies reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// Route setup, scrolling, checkpoint editing, round accessors and APT lifecycle.
// The previously recovered getters, preset import and random generators are retained.
// ARTIST pseudocode/assembly defines behavior; DecFIGS defines declaration shape.
// ===================================================================================

#include "GameSource/Gui/Flow/Screen/Components/BrnSelectRoutes.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnSelectRoutes.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "GameSource/Gui/BrnGuiCache.h"              // GuiCache (preset events, landmark info, online game mode)
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"      // GuiEventUpdateSatNav::SatNavIconInfo
#include "GameSource/GameState/BrnGameStateSharedIO.h"   // SpecificGameModeEventInterface::Event
#include "GameSource/Gui/BrnGuiWorldDataController.h"  // WorldDataController::GetTotalNumberOfOnlineLandmarks
#include "GameShared/GameClasses/Containers/CgsFastBitArray.h"   // the selected-candidate bit sets
#include "GameShared/GameClasses/Numeric/CgsRandom.h"            // the local generator

#include "GameSource/Gui/Events/BrnGuiEventNetworkGameParams.h"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include <cstring>

#include <cmath>   // sqrtf (the candidate distance test)

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnSelectRoutes.h".

namespace BrnGui
{
    // DWARF BrnSelectRoutes.cpp:36/:38/:39, in ARTIST's .rdata order (0x8204CA4C / 0x8204CA50 /
    // 0x8204CA54).
    const s32 SelectRoutes::KI_NUM_DISPLAYABLE_CHECKPOINTS = 6;
    const f32 SelectRoutes::KF_MIN_ROUTE_DISTANCE = 1000.0f;
    const f32 SelectRoutes::KF_MIN_CHECKPOINT_DISTANCE = 200.0f;

    // DWARF BrnSelectRoutes.cpp:48; ARTIST .data 0x82F25298 -> 0x8204B4F8 / 0x82049C28 / 0x820490C8.
    // DWARF class statics, lengths and all.
    const char SelectRoutes::KAC_ADD_ROUND_STRING_ID[30]          = "ONLINE_SELECT_ROUTE_ADD_ROUND";        // 0x8204C9CC
    const char SelectRoutes::KAC_DONE_STRING_ID[24]               = "ONLINE_GAME_OPTION_DONE";              // 0x8204C9EC
    const char SelectRoutes::KAC_ROUND_STRING_FORMAT_ID[35]       = "$ONLINE_SELECT_ROUTE_ADD_ROUND_%d";    // 0x8204CA04
    const char SelectRoutes::KAC_ROUND_STRING_ID[35]              = "ONLINE_SELECT_ROUTE_CHECKPOINT_NUM";   // 0x8204CA28 (34 characters on X360, 33 on PS3)
    const char SelectRoutes::KAC_START_POINT_TITLE_STRING_ID[33]  = "$ONLINE_SELECT_ROUTE_START_POINT";     // 0x8204CA74
    const char SelectRoutes::KAC_FINISH_POINT_TITLE_STRING_ID[34] = "$ONLINE_SELECT_ROUTE_FINISH_POINT";    // 0x8204CAB8

    const char* SelectRoutes::KPC_ARROW_ANIMATION_STATES[3] = { "invisible", "visible", "animate" };

    // ---- SetRouteFromPresetEvent --------------------------------------------------
    // Take the preset event's route for the current round: one checkpoint per landmark plus
    // the start. Checkpoint 0 is the start (its traffic-light trigger and that event start's
    // county); every other checkpoint takes the event's landmark and the landmark's county.
    // In online Road Rage the next round gets the same checkpoint count and counties (the
    // landmarks themselves are only written for the current round).
    void SelectRoutes::SetRouteFromPresetEvent(s32 liPresetEventID)
    {
        const BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface::Event* lpEvent =
            mpGuiCache->GetPresetEventFromEventID(liPresetEventID);
        const s32 liRound = miCurrentRound;

        maiNumCheckpoints[liRound] = lpEvent->GetNumLandmarks() + 1;
        if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
        {
            maiNumCheckpoints[liRound + 1] = lpEvent->GetNumLandmarks() + 1;
        }

        for (s32 liCheckpoint = 0; liCheckpoint < maiNumCheckpoints[liRound]; ++liCheckpoint)
        {
            CheckpointData& lrCheckpoint = maCheckpointData[liCheckpoint];

            if (liCheckpoint == 0)
            {
                lrCheckpoint.maStartLightTriggerID[liRound] = lpEvent->GetTrafficLightTriggerId();

                const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
                    mpGuiCache->GetEventStartInfoFromLightTriggerID(lrCheckpoint.maStartLightTriggerID[liRound]);
                CGS_ASSERT_AT(lpEventStart, "lpEventStart", CGS_ARTIST_FILE, 1204);

                lrCheckpoint.maeSelectedCounty[liRound] = static_cast<BrnWorld::ECounty>(lpEventStart->GetCounty());
                if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
                {
                    lrCheckpoint.maeSelectedCounty[liRound + 1] = static_cast<BrnWorld::ECounty>(lpEventStart->GetCounty());
                }
            }
            else
            {
                lrCheckpoint.maLandmarkIndex[liRound] = lpEvent->GetLandmark(liCheckpoint - 1);

                GuiEventUpdateSatNav::SatNavIconInfo lLandmarkInfo;
                mpGuiCache->GetLandmarkInfoFromIndex(lrCheckpoint.maLandmarkIndex[liRound], &lLandmarkInfo);

                lrCheckpoint.maeSelectedCounty[liRound] = lLandmarkInfo.GetCounty();
                if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
                {
                    lrCheckpoint.maeSelectedCounty[liRound + 1] = lLandmarkInfo.GetCounty();
                }
            }
        }
    }

    namespace
    {
        // Candidates for the first checkpoint (or, for the start point, the start) must lie at
        // least SelectRoutes::KF_MIN_CHECKPOINT_DISTANCE from the other end of that first leg.

        // The candidate bit sets: one bit per event start / per online landmark slot.
        const u32 KU_MAX_EVENT_STARTS      = 175;
        const u32 KU_MAX_LANDMARK_SLOTS    = 512;
    }

    // ---- GenerateRandomLandmark ---------------------------------------------------
    // Gather every online landmark in the county (E_COUNTY_COUNT == anywhere) that is not
    // already the previous or the next checkpoint of the round and, for the first checkpoint,
    // lies far enough from the round's start; then pick one of them at random. The generator is
    // seeded from the GUI clock and then advanced once per round number, so successive rounds
    // pick differently.
    BrnGameState::LandmarkIndex SelectRoutes::GenerateRandomLandmark(s32 liRoundNumber,
                                                                     s32 liCheckpointItem,
                                                                     BrnWorld::ECounty leCounty)
    {
        s32 liNumValidLandmarks = 0;
        s32 liNumLandmarks      = 0;
        s32 liLandmarkIndex;
        GuiEventUpdateSatNav::SatNavIconInfo lIconInfo;

        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
            mpGuiCache->GetEventStartInfoFromLightTriggerID(maCheckpointData[0].maStartLightTriggerID[miCurrentRound]);
        CGS_ASSERT_AT(lpEventStart, "lpEventStart", CGS_ARTIST_FILE, 715);
        const Vector3 lStartPosition = lpEventStart->GetPosition();

        CGS_ASSERT_AT(liCheckpointItem > 0, "liCheckpointItem > 0", CGS_ARTIST_FILE, 719);

        BrnGameState::LandmarkIndex lLandmarkIndex(-1);

        CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 724);

        CgsNumeric::Random lRandom;
        lRandom.Construct();
        lRandom.SetSeed(static_cast<u32>(mpGuiCache->GetTime() * 100.0f));   // 0x820049E0

        const s32 liNumIcons = mpGuiCache->GetWorldDataController()->GetTotalNumberOfOnlineLandmarks();

        CgsContainers::FastBitArray<KU_MAX_LANDMARK_SLOTS> lSelectedLandmarks;
        lSelectedLandmarks.Construct();

        for (s32 liRoundIndex = 0; liRoundIndex < liRoundNumber; ++liRoundIndex)
        {
            lRandom.RandomInt(0, liNumIcons - 1);
        }

        for (liLandmarkIndex = 0; liLandmarkIndex < liNumIcons; ++liLandmarkIndex)
        {
            mpGuiCache->GetOnlineLandmarkInfoAtPositionInList(liLandmarkIndex, &lIconInfo);

            if (lIconInfo.GetIconType() == GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_LANDMARK)
            {
                const Vector3 lDistance = Vector3(lIconInfo.GetPositionLane().GetVector()) - lStartPosition;

                if ((lIconInfo.GetCounty() == leCounty || leCounty == BrnWorld::E_COUNTY_COUNT) &&
                    (liCheckpointItem == 1 ||
                     maCheckpointData[liCheckpointItem - 1].maLandmarkIndex[liRoundNumber] != lIconInfo.GetLandmarkIndexHalf()) &&
                    (liCheckpointItem == maiNumCheckpoints[miCurrentRound] - 1 ||
                     maCheckpointData[liCheckpointItem + 1].maLandmarkIndex[liRoundNumber] != lIconInfo.GetLandmarkIndexHalf()) &&
                    (liCheckpointItem > 1 || rw::math::vpu::Magnitude(lDistance) >= KF_MIN_CHECKPOINT_DISTANCE))
                {
                    ++liNumValidLandmarks;
                    lSelectedLandmarks.SetBit(liNumLandmarks);
                }

                ++liNumLandmarks;
            }
        }

        CGS_ASSERT_AT(!lSelectedLandmarks.IsZero(), "!lSelectedLandmarks.IsZero()", CGS_ARTIST_FILE, 772);

        liLandmarkIndex = lRandom.RandomInt(0, liNumValidLandmarks - 1);

        liNumValidLandmarks = 0;
        for (CgsContainers::FastBitArray<KU_MAX_LANDMARK_SLOTS>::Iterator lIterator = lSelectedLandmarks.Begin();
             lIterator != lSelectedLandmarks.End(); ++lIterator)
        {
            if (lSelectedLandmarks.IsBitSet(lIterator))
            {
                if (liNumValidLandmarks == liLandmarkIndex)
                {
                    mpGuiCache->GetOnlineLandmarkInfoAtPositionInList(lIterator.GetIndex(), &lIconInfo);
                    lLandmarkIndex = BrnGameState::LandmarkIndex(lIconInfo.GetLandmarkIndexHalf());
                    break;
                }
                ++liNumValidLandmarks;
            }
        }

        return lLandmarkIndex;
    }

    // ---- GenerateRandomFinishPoint ------------------------------------------------
    // GenerateRandomLandmark over the online finish points instead of the online landmarks.
    BrnGameState::LandmarkIndex SelectRoutes::GenerateRandomFinishPoint(s32 liRoundNumber,
                                                                        s32 liCheckpointItem,
                                                                        BrnWorld::ECounty leCounty)
    {
        s32 liNumValidLandmarks = 0;
        s32 liNumLandmarks      = 0;
        s32 liLandmarkIndex;
        GuiEventUpdateSatNav::SatNavIconInfo lIconInfo;

        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
            mpGuiCache->GetEventStartInfoFromLightTriggerID(maCheckpointData[0].maStartLightTriggerID[miCurrentRound]);
        CGS_ASSERT_AT(lpEventStart, "lpEventStart", CGS_ARTIST_FILE, 827);
        const Vector3 lStartPosition = lpEventStart->GetPosition();

        CGS_ASSERT_AT(liCheckpointItem > 0, "liCheckpointItem > 0", CGS_ARTIST_FILE, 831);

        BrnGameState::LandmarkIndex lLandmarkIndex(-1);

        CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 836);

        CgsNumeric::Random lRandom;
        lRandom.Construct();
        lRandom.SetSeed(static_cast<u32>(mpGuiCache->GetTime() * 100.0f));   // 0x820049E0

        const s32 liNumIcons = mpGuiCache->GetNumOnlineFinishPoints();

        CgsContainers::FastBitArray<KU_MAX_LANDMARK_SLOTS> lSelectedLandmarks;
        lSelectedLandmarks.Construct();

        for (s32 liRoundIndex = 0; liRoundIndex < liRoundNumber; ++liRoundIndex)
        {
            lRandom.RandomInt(0, liNumIcons - 1);
        }

        for (liLandmarkIndex = 0; liLandmarkIndex < liNumIcons; ++liLandmarkIndex)
        {
            mpGuiCache->GetOnlineFinishPoint(liLandmarkIndex, &lIconInfo);

            if (lIconInfo.GetIconType() == GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_LANDMARK)
            {
                const Vector3 lDistance = Vector3(lIconInfo.GetPositionLane().GetVector()) - lStartPosition;

                if ((lIconInfo.GetCounty() == leCounty || leCounty == BrnWorld::E_COUNTY_COUNT) &&
                    (liCheckpointItem == 1 ||
                     maCheckpointData[liCheckpointItem - 1].maLandmarkIndex[liRoundNumber] != lIconInfo.GetLandmarkIndexHalf()) &&
                    (liCheckpointItem == maiNumCheckpoints[miCurrentRound] - 1 ||
                     maCheckpointData[liCheckpointItem + 1].maLandmarkIndex[liRoundNumber] != lIconInfo.GetLandmarkIndexHalf()) &&
                    (liCheckpointItem > 1 || rw::math::vpu::Magnitude(lDistance) >= KF_MIN_CHECKPOINT_DISTANCE))
                {
                    ++liNumValidLandmarks;
                    lSelectedLandmarks.SetBit(liNumLandmarks);
                }

                ++liNumLandmarks;
            }
        }

        CGS_ASSERT_AT(!lSelectedLandmarks.IsZero(), "!lSelectedLandmarks.IsZero()", CGS_ARTIST_FILE, 884);

        liLandmarkIndex = lRandom.RandomInt(0, liNumValidLandmarks - 1);

        liNumValidLandmarks = 0;
        for (CgsContainers::FastBitArray<KU_MAX_LANDMARK_SLOTS>::Iterator lIterator = lSelectedLandmarks.Begin();
             lIterator != lSelectedLandmarks.End(); ++lIterator)
        {
            if (lSelectedLandmarks.IsBitSet(lIterator))
            {
                if (liNumValidLandmarks == liLandmarkIndex)
                {
                    mpGuiCache->GetOnlineFinishPoint(lIterator.GetIndex(), &lIconInfo);
                    lLandmarkIndex = BrnGameState::LandmarkIndex(lIconInfo.GetLandmarkIndexHalf());
                    break;
                }
                ++liNumValidLandmarks;
            }
        }

        return lLandmarkIndex;
    }

    // ---- GenerateRandomStartPoint -------------------------------------------------
    // Gather every event start in the county (E_COUNTY_COUNT == anywhere) at least the
    // first-leg distance away from the round's first checkpoint, pick one at random (same
    // clock seed and per-round advance as the landmark pickers) and return its traffic-light
    // trigger id.
    BrnTraffic::LightTriggerId SelectRoutes::GenerateRandomStartPoint(s32 liRoundNumber, BrnWorld::ECounty leCounty)
    {
        BrnTraffic::LightTriggerId lTriggerID;
        lTriggerID.SetInvalid();

        u32 luNumValidEvents = 0;
        u32 luEventIndex;

        CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 943);

        GuiEventUpdateSatNav::SatNavIconInfo lIconInfo;
        mpGuiCache->GetLandmarkInfoFromIndex(maCheckpointData[1].maLandmarkIndex[miCurrentRound], &lIconInfo);
        const Vector3 lFirstCheckpointPosition = Vector3(lIconInfo.GetPositionLane().GetVector());

        CgsNumeric::Random lRandom;
        lRandom.Construct();
        lRandom.SetSeed(static_cast<u32>(mpGuiCache->GetTime() * 100.0f));   // 0x820049E0

        const u32 luNumEvents = mpGuiCache->GetNumEventStarts();

        CgsContainers::FastBitArray<KU_MAX_EVENT_STARTS> lSelectedEvents;
        lSelectedEvents.Construct();

        for (s32 liRoundIndex = 0; liRoundIndex < liRoundNumber; ++liRoundIndex)
        {
            lRandom.RandomUInt(0, luNumEvents - 1);
        }

        for (luEventIndex = 0; luEventIndex < luNumEvents; ++luEventIndex)
        {
            const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
                mpGuiCache->GetEventStartInfoFromIndex(luEventIndex);
            CGS_ASSERT_AT(lpEventStart, "lpEventStart", CGS_ARTIST_FILE, 964);

            const Vector3 lDistance = lpEventStart->GetPosition() - lFirstCheckpointPosition;

            if ((static_cast<BrnWorld::ECounty>(lpEventStart->GetCounty()) == leCounty || leCounty == BrnWorld::E_COUNTY_COUNT) &&
                rw::math::vpu::Magnitude(lDistance) >= KF_MIN_CHECKPOINT_DISTANCE)
            {
                ++luNumValidEvents;
                lSelectedEvents.SetBit(luEventIndex);
            }
        }

        CGS_ASSERT_AT(!lSelectedEvents.IsZero(), "!lSelectedEvents.IsZero()", CGS_ARTIST_FILE, 980);

        luEventIndex = lRandom.RandomUInt(0, luNumValidEvents - 1);

        luNumValidEvents = 0;
        for (CgsContainers::FastBitArray<KU_MAX_EVENT_STARTS>::Iterator lIterator = lSelectedEvents.Begin();
             lIterator != lSelectedEvents.End(); ++lIterator)
        {
            if (lSelectedEvents.IsBitSet(lIterator))
            {
                if (luNumValidEvents == luEventIndex)
                {
                    const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
                        mpGuiCache->GetEventStartInfoFromIndex(lIterator.GetIndex());
                    CGS_ASSERT_AT(lpEventStart, "lpEventStart", CGS_ARTIST_FILE, 992);
                    lTriggerID = lpEventStart->GetLightTriggerID();
                    break;
                }
                ++luNumValidEvents;
            }
        }

        return lTriggerID;
    }

    namespace
    {
        // ARTIST OutputGuiEvent<GuiAudioTriggerEvent> @82436890 posts this exact
        // wrapper on channel 40. The homed GuiAudioTriggerEvent has a legacy PC
        // header, so only its canonical 100-byte payload belongs in this record.
        struct GuiAudioTriggerWire
        {
            s32 miSize;
            s32 miType;
            s32 miOffset;
            GuiAudioTriggerWirePayload457 mPayload;
        };
        CGS_STATIC_ASSERT((sizeof(GuiAudioTriggerWire) == 112), "ARTIST GUI audio trigger wrapper");

        void PostMenuAudio(CgsGui::StateInterface* lpStateInterface, s32 liAction,
                           const char* lpacLabel)
        {
            GuiAudioTriggerEvent lAudio;
            lAudio.Construct(liAction, "", lpacLabel, "");
            GuiAudioTriggerWire lWire = { 100, 457, 12, {} };
            std::memcpy(&lWire.mPayload, lAudio.macComponent, sizeof(lWire.mPayload));
            lpStateInterface->GetOutputEventQueue()->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lWire), 40,
                static_cast<s32>(sizeof(lWire)));
        }
    }

    // ARTIST 82418BB8; DecFIGS BrnSelectRoutes.cpp:73.
    void SelectRoutes::Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                                 const char* lpacParentName)
    {
        // DWARF locals (DecFIGS BrnGuiComponentUnity, BrnSelectRoutes.cpp:75-77); the row pointer gives
        // ARTIST 82418BB8's per-row base. The trigger store is the inlined LightTriggerId::SetInvalid().
        u32             luRoundNumber;
        s32             liCheckpointIndex;
        CheckpointData* lpCheckpointData;

        CgsGui::GuiComponent::Construct(lpacName, lpStateInterface, lpacParentName);
        miCurrentRound = 0;
        miStartItem = 0;
        mpGuiCache = 0;
        mMenuOptions.Construct("CheckpointItem", lpStateInterface,
                               KI_NUM_DISPLAYABLE_CHECKPOINTS, 0, 0xFFFFFFFFull);
        mUpArrowAnimator.Construct("ArrowUp_anim", lpStateInterface, 0);
        mDownArrowAnimator.Construct("ArrowDown_anim", lpStateInterface, 0);
        for (luRoundNumber = 0; luRoundNumber < KI_MAX_ROUNDS; luRoundNumber++)
            maiNumCheckpoints[luRoundNumber] = 1;
        for (liCheckpointIndex = 0; liCheckpointIndex < KI_MAX_CHECKPOINTS; liCheckpointIndex++)
        {
            lpCheckpointData = &maCheckpointData[liCheckpointIndex];
            for (luRoundNumber = 0; luRoundNumber < KI_MAX_ROUNDS; luRoundNumber++)
            {
                lpCheckpointData->maeSelectedCounty[luRoundNumber] = BrnWorld::ECounty(0);
                lpCheckpointData->maLandmarkIndex[luRoundNumber] = BrnGameState::LandmarkIndex(0);
                lpCheckpointData->maStartLightTriggerID[luRoundNumber].SetInvalid();
            }
        }
    }

    // ARTIST 82418CB8. Names are the component's own GuiComponent identities.
    void SelectRoutes::AppendExpectedAptComponent(GuiFlow leFlow, GuiCache* lpGuiCache)
    {
        mMenuOptions.AppendExpectedAptComponent(leFlow, lpGuiCache);
        lpGuiCache->AppendExpectedAptComponent(leFlow, mUpArrowAnimator.GetName());
        lpGuiCache->AppendExpectedAptComponent(leFlow, mDownArrowAnimator.GetName());
    }

    // ARTIST 82418D00 is a tail call through menu slot 5.
    void SelectRoutes::Update()
    {
        mMenuOptions.Update();
    }

    // ARTIST 82418D18: menu slot 6 is Clear, then both arrows become invisible.
    void SelectRoutes::Hide()
    {
        mMenuOptions.Clear();
        mUpArrowAnimator.Run(KPC_ARROW_ANIMATION_STATES[0]);
        mDownArrowAnimator.Run(KPC_ARROW_ANIMATION_STATES[0]);
    }

    // ARTIST 8242D728. The original only reveals the down arrow here.
    void SelectRoutes::Show()
    {
        mMenuOptions.SetupMenu(KI_NUM_DISPLAYABLE_CHECKPOINTS, false);
        miStartItem = 0;
        SetupMenuText();
        mDownArrowAnimator.Run(KPC_ARROW_ANIMATION_STATES[1]);
    }

    // ARTIST 0x82418D78 (DWARF BrnSelectRoutes.cpp:1241; the parameter is liMenuItem, the only local, and the
    // count is the header-inline GetNumberCheckpoints(round) read afresh at every test: ARTIST reloads
    // `maiNumCheckpoints[miCurrentRound]` 0x82418DA0 / 0x82418DE4 / 0x82418E18 / 0x82418E38). The home-run mode
    // is read once and tested three times (0x82418D9C / 0x82418DDC / 0x82418E10).
    SelectRoutes::EMenuItemType SelectRoutes::GetMenuItemType(s32 liMenuItem) const
    {
        if (liMenuItem == 0)
        {
            return E_MENU_ITEM_TYPE_START_POINT;
        }

        if (mpGuiCache->GetOnlineGameMode() != BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN)
        {
            if ((liMenuItem == GetNumberCheckpoints(miCurrentRound) && GetNumberCheckpoints(miCurrentRound) < KI_MAX_CHECKPOINTS) ||
                (liMenuItem == GetNumberCheckpoints(miCurrentRound) - 1 && GetNumberCheckpoints(miCurrentRound) == KI_MAX_CHECKPOINTS))
            {
                return E_MENU_ITEM_TYPE_FINISH_POINT;
            }
        }

        if (mpGuiCache->GetOnlineGameMode() != BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN)
        {
            if (liMenuItem == GetNumberCheckpoints(miCurrentRound) - 1 && GetNumberCheckpoints(miCurrentRound) < KI_MAX_CHECKPOINTS)
            {
                return E_MENU_ITEM_TYPE_ADD_CHECKPOINT;
            }
        }

        if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN)
        {
            if (liMenuItem == GetNumberCheckpoints(miCurrentRound) && GetNumberCheckpoints(miCurrentRound) < KI_MAX_CHECKPOINTS)
            {
                return E_MENU_ITEM_TYPE_ADD_CHECKPOINT;
            }
        }

        if ((liMenuItem == GetNumberCheckpoints(miCurrentRound) + 1 && GetNumberCheckpoints(miCurrentRound) < KI_MAX_CHECKPOINTS) ||
            (liMenuItem == GetNumberCheckpoints(miCurrentRound) && GetNumberCheckpoints(miCurrentRound) == KI_MAX_CHECKPOINTS))
        {
            return E_MENU_ITEM_TYPE_DONE;
        }

        return E_MENU_ITEM_TYPE_CHECKPOINT;
    }

    // ARTIST 82426208. No matching preset returns index 0, as the original does.
    u32 SelectRoutes::GetStartPointEventIndex(s32 liRoundNumber) const
    {
        // DWARF locals luEventIndex / luNumEvents / lpEventStart (cpp:565..567); GetNumPresetEvents
        // is inlined (ARTIST 0x82426220). Left (88.3): the two compared loads take r11/r10 the other way
        // round (0x824262C4); both operand orders tried.
        uint32_t luEventIndex;
        uint32_t luNumEvents = mpGuiCache->GetNumPresetEvents();
        for (luEventIndex = 0; luEventIndex < luNumEvents; ++luEventIndex)
        {
            const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
                mpGuiCache->GetEventStartInfoFromLightTriggerID(mpGuiCache->GetPresetEvent(luEventIndex)->GetTrafficLightTriggerId());
            CGS_ASSERT_AT(lpEventStart, "lpEventStart", CGS_ARTIST_FILE, 574);
            if (mpGuiCache->GetPresetEvent(luEventIndex)->GetTrafficLightTriggerId() ==
                maCheckpointData[0].maStartLightTriggerID[liRoundNumber])
                return luEventIndex;
        }
        return 0;
    }

    // ARTIST 824262F8. The row text references dynamically formatted localisation IDs.
    void SelectRoutes::SetupMenuText()
    {
        s32 liNumCheckpoints = GetNumberCheckpoints(miCurrentRound);

        for (s32 liIndex = 0; liIndex < KI_NUM_DISPLAYABLE_CHECKPOINTS; ++liIndex)
        {
            char lacCheckpointStringID[64];
            s32 liCheckpointNumber = miStartItem + liIndex;
            EMenuItemType leMenuItemType = GetMenuItemType(liCheckpointNumber);

            CgsCore::SPrintf(lacCheckpointStringID, sizeof(lacCheckpointStringID), KAC_ROUND_STRING_FORMAT_ID, liIndex);

            switch (leMenuItemType)
            {
            case E_MENU_ITEM_TYPE_START_POINT:
                mpStateInterface->GetLanguageManager()->FormatAndAddText(&lacCheckpointStringID[1], &KAC_START_POINT_TITLE_STRING_ID[1]);
                break;

            case E_MENU_ITEM_TYPE_FINISH_POINT:
                mpStateInterface->GetLanguageManager()->FormatAndAddText(&lacCheckpointStringID[1], &KAC_FINISH_POINT_TITLE_STRING_ID[1]);
                break;

            case E_MENU_ITEM_TYPE_ADD_CHECKPOINT:
                mpStateInterface->GetLanguageManager()->FormatAndAddText(&lacCheckpointStringID[1], KAC_ADD_ROUND_STRING_ID);
                break;

            case E_MENU_ITEM_TYPE_DONE:
                mpStateInterface->GetLanguageManager()->FormatAndAddText(&lacCheckpointStringID[1], KAC_DONE_STRING_ID);
                break;

            case E_MENU_ITEM_TYPE_CHECKPOINT:
            {
                char laacFormatBuffer[2][64];

                CgsCore::SPrintf(laacFormatBuffer[0], sizeof(laacFormatBuffer[0]), "%d", liCheckpointNumber);
                if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN)
                {
                    CgsCore::SPrintf(laacFormatBuffer[1], sizeof(laacFormatBuffer[1]), "%d", maiNumCheckpoints[miCurrentRound] - 1);
                }
                else
                {
                    CgsCore::SPrintf(laacFormatBuffer[1], sizeof(laacFormatBuffer[1]), "%d", maiNumCheckpoints[miCurrentRound] - 2);
                }

                mpStateInterface->GetLanguageManager()->FormatAndAddText(
                    &lacCheckpointStringID[1], KAC_ROUND_STRING_ID,
                    CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP, 2,
                    laacFormatBuffer[0], CgsLanguage::LanguageManager::E_FORMAT_INTEGER,
                    laacFormatBuffer[1], CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                break;
            }

            default:
                CGS_FAIL_STREAM_AT("invalid menu item type of " << static_cast<s32>(leMenuItemType) << "\n", CGS_ARTIST_FILE, 1127);
                break;
            }

            mMenuOptions.SetText(liIndex, lacCheckpointStringID);

            if ((liNumCheckpoints < KI_MAX_CHECKPOINTS && liCheckpointNumber <= liNumCheckpoints + 1) ||
                (liNumCheckpoints == KI_MAX_CHECKPOINTS && liCheckpointNumber < KI_MAX_CHECKPOINTS + 1))
            {
                mMenuOptions.Enable(liIndex);
            }
            else
            {
                mMenuOptions.Disable(liIndex);
            }
        }
    }

    // ARTIST 82431400: seed missing routes, retaining an explicitly selected preset.
    void SelectRoutes::Setup(const GuiEventNetworkGameParams* lpGameParams, GuiCache* lpGuiCache)
    {
        s32 liRandomEventIndex = 0;

        CGS_ASSERT_AT(lpGameParams, "lpGameParams", CGS_ARTIST_FILE, 469);
        CGS_ASSERT_AT(lpGuiCache, "lpGuiCache", CGS_ARTIST_FILE, 470);
        mpGuiCache = lpGuiCache;
        miStartItem = 0;
        const u32 luNumEvents = static_cast<u32>(mpGuiCache->GetNumPresetEvents());
        CGS_ASSERT_STREAM_AT(luNumEvents > 0, "There are no races to select from", CGS_ARTIST_FILE, 477);

        CgsNumeric::Random lRandomNumber;
        lRandomNumber.Construct();
        lRandomNumber.SetSeed(static_cast<u32>(mpGuiCache->GetTime() * 100.0f));   // 0x820049E0

        for (s32 liRoundNumber = 0; liRoundNumber < lpGameParams->miNumRounds; ++liRoundNumber)
        {
            // Road rage plays its rounds in pairs: the second of a pair keeps the first one's event.
            if (mpGuiCache->GetOnlineGameMode() != BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE ||
                (liRoundNumber % 2) == 0)
            {
                liRandomEventIndex = lRandomNumber.RandomInt(0, luNumEvents - 1);
            }

            const BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface::Event* lpSelectedEvent =
                mpGuiCache->GetPresetEvent(liRandomEventIndex);

            for (u32 luEventIndex = 0; luEventIndex < luNumEvents; ++luEventIndex)
            {
                const BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface::Event* lpEvent =
                    mpGuiCache->GetPresetEvent(luEventIndex);
                if (lpEvent->GetEventID() == lpGameParams->maEvents[liRoundNumber].GetEventID())
                {
                    // The params carry the same 44-byte event record (ARTIST 0x8243179C mr r28, r23).
                    lpSelectedEvent = reinterpret_cast<const BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface::Event*>(
                        &lpGameParams->maEvents[liRoundNumber]);
                    break;
                }
            }

            maiNumCheckpoints[liRoundNumber] = lpSelectedEvent->GetNumLandmarks() + 1;

            for (s32 liCheckpointIndex = 0; liCheckpointIndex < maiNumCheckpoints[liRoundNumber]; ++liCheckpointIndex)
            {
                CheckpointData* lpCheckpointData = &maCheckpointData[liCheckpointIndex];

                if (GetMenuItemType(liCheckpointIndex) == E_MENU_ITEM_TYPE_START_POINT)
                {
                    lpCheckpointData->maStartLightTriggerID[liRoundNumber] = lpSelectedEvent->GetTrafficLightTriggerId();

                    const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
                        mpGuiCache->GetEventStartInfoFromLightTriggerID(
                            lpCheckpointData->maStartLightTriggerID[liRoundNumber]);
                    CGS_ASSERT_AT(lpEventStart, "lpEventStart", CGS_ARTIST_FILE, 520);

                    lpCheckpointData->maeSelectedCounty[liRoundNumber] =
                        static_cast<BrnWorld::ECounty>(lpEventStart->GetCounty());
                }
                else
                {
                    lpCheckpointData->maLandmarkIndex[liRoundNumber] = lpSelectedEvent->GetLandmark(liCheckpointIndex - 1);

                    GuiEventUpdateSatNav::SatNavIconInfo lIconInfo;
                    mpGuiCache->GetLandmarkInfoFromIndex(lpCheckpointData->maLandmarkIndex[liRoundNumber], &lIconInfo);
                    lpCheckpointData->maeSelectedCounty[liRoundNumber] = lIconInfo.GetCounty();
                }
            }
        }
    }

    // ARTIST 82426810. If the add row lies outside the six visible slots, scroll to it. DWARF lists no local for the
    // function; the PS3 line table (BrnSelectRoutes.cpp:1302..:1337) shows one HighlightIndex statement per arm
    // (:1314 / :1328 / :1334), and the XDK merges their common tail itself (ARTIST's single `bctrl` at 0x824268A0).
    void SelectRoutes::HighlightAddCheckpoint()
    {
        if (maiNumCheckpoints[miCurrentRound] == KI_MAX_CHECKPOINTS)
            return;
        if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN)
        {
            if (maiNumCheckpoints[miCurrentRound] - miStartItem >= KI_NUM_DISPLAYABLE_CHECKPOINTS)
            {
                miStartItem = maiNumCheckpoints[miCurrentRound] - 5;
                SetupMenuText();
                mMenuOptions.HighlightIndex(5);
            }
            else
            {
                mMenuOptions.HighlightIndex(maiNumCheckpoints[miCurrentRound] - miStartItem);
            }
        }
        else
        {
            if (maiNumCheckpoints[miCurrentRound] - miStartItem - 1 >= KI_NUM_DISPLAYABLE_CHECKPOINTS)
            {
                miStartItem = maiNumCheckpoints[miCurrentRound] - 6;
                SetupMenuText();
                mMenuOptions.HighlightIndex(5);
            }
            else
            {
                mMenuOptions.HighlightIndex(maiNumCheckpoints[miCurrentRound] - miStartItem - 1);
            }
        }
    }

    // ARTIST 82435F18: changing an existing start/checkpoint through the original generators.
    bool SelectRoutes::SelectRandomLandmark(s32 liCheckpointItem, BrnWorld::ECounty leCounty)
    {
        if (liCheckpointItem == 0)
        {
            // ARTIST 0x82435F44..0x82435F4C: the result is copied out through the pointer the callee returns
            // (`lwz r4, 0(r3)`), the shape of an assignment into the DWARF local lStartPoint (cpp:606).
            BrnTraffic::LightTriggerId lStartPoint;
            lStartPoint = GenerateRandomStartPoint(miCurrentRound, leCounty);
            if (!lStartPoint.IsValid())
            {
                CGS_FAIL_AT("Couldn't find startpoint for county", CGS_ARTIST_FILE, 611);
                return false;
            }
            const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart = mpGuiCache->GetEventStartInfoFromLightTriggerID(lStartPoint);
            CGS_ASSERT_AT(lpEventStart, "lpEventStart", CGS_ARTIST_FILE, 616);
            maCheckpointData[0].maStartLightTriggerID[miCurrentRound] = lpEventStart->GetLightTriggerID();
            maCheckpointData[0].maeSelectedCounty[miCurrentRound] = static_cast<BrnWorld::ECounty>(lpEventStart->GetCounty());
            if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
            {
                maCheckpointData[0].maStartLightTriggerID[miCurrentRound + 1] = lpEventStart->GetLightTriggerID();
                maCheckpointData[0].maeSelectedCounty[miCurrentRound + 1] = static_cast<BrnWorld::ECounty>(lpEventStart->GetCounty());
            }
        }
        else
        {
            // ARTIST 0x824360A4..0x824360B4: `lhz r4, 0(r3) ; extsh ; cmpwi -1` -- the DWARF local lCheckpoint
            // (cpp:631) assigned from whichever generator ran, then tested through LandmarkIndex::operator s32.
            GuiEventUpdateSatNav::SatNavIconInfo lIconInfo;   // DWARF cpp:630, declared before lCheckpoint (cpp:631)
            BrnGameState::LandmarkIndex lCheckpoint;
            if (liCheckpointItem == maiNumCheckpoints[miCurrentRound] - 1 &&
                mpGuiCache->GetOnlineGameMode() != BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN)
                lCheckpoint = GenerateRandomFinishPoint(miCurrentRound, liCheckpointItem, leCounty);
            else
                lCheckpoint = GenerateRandomLandmark(miCurrentRound, liCheckpointItem, leCounty);
            if (static_cast<s32>(lCheckpoint) == -1)
            {
                CGS_FAIL_AT("Couldn't find landmark for county", CGS_ARTIST_FILE, 645);
                return false;
            }
            mpGuiCache->GetLandmarkInfoFromIndex(lCheckpoint, &lIconInfo);
            maCheckpointData[liCheckpointItem].maLandmarkIndex[miCurrentRound] =
                BrnGameState::LandmarkIndex(lIconInfo.GetLandmarkIndexHalf());
            maCheckpointData[liCheckpointItem].maeSelectedCounty[miCurrentRound] = lIconInfo.GetCounty();
            if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
            {
                maCheckpointData[liCheckpointItem].maLandmarkIndex[miCurrentRound + 1] =
                    BrnGameState::LandmarkIndex(lIconInfo.GetLandmarkIndexHalf());
                maCheckpointData[liCheckpointItem].maeSelectedCounty[miCurrentRound + 1] = lIconInfo.GetCounty();
            }
        }
        return true;
    }

    // ARTIST 82483878; round is the argument, not miCurrentRound.
    void SelectRoutes::SetStartLightTriggerID(s32 liRoundNumber, BrnTraffic::LightTriggerId lStartLightTriggerID)
    {
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpStart = mpGuiCache->GetEventStartInfoFromLightTriggerID(lStartLightTriggerID);
        CGS_ASSERT_AT(lpStart,
            "lpEventStart",
                "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnSelectRoutes.h", 360 /* ARTIST 0x824838B0 */);

        maCheckpointData[0].maeSelectedCounty[liRoundNumber] = static_cast<BrnWorld::ECounty>(lpStart->GetCounty());
        maCheckpointData[0].maStartLightTriggerID[liRoundNumber] = lStartLightTriggerID;
        if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
        {
            maCheckpointData[0].maeSelectedCounty[liRoundNumber + 1] = static_cast<BrnWorld::ECounty>(lpStart->GetCounty());
            maCheckpointData[0].maStartLightTriggerID[liRoundNumber + 1] = lStartLightTriggerID;
        }
    }

    // SetCurrentlySelectedCheckpointLandmark (ARTIST 82489B18, DWARF BrnSelectRoutes.h:378) is header-inline now:
    // ARTIST's COMDAT copy sits in the online-screen unity, which sees no body for GetMenuItemType, so it reloads
    // the menu highlight after each of the three calls (the in-file copy CSEs it).

    // RemoveLastCheckpoint (ARTIST 82483920, DWARF BrnSelectRoutes.h:410) is header-inline too: see the header.


    // GetNumberCheckpoints / GetStartLightTriggerID / SetCurrentRound / GetCurrentRound /
    // GetCurrentMenuItemType are header-inline (BrnSelectRoutes.h).

    // ARTIST 8243B040. State queues carry the controller payload without GuiEvent's
    // explicit PC queue header. Keep this boundary separate from the event producer.
    SelectRoutes::EChangedItem SelectRoutes::HandleControllerInput(const CgsModule::Event* lpControllerEvent)
    {
        // The state queue hands over the bare payload: the pad, then the button (ARTIST 0x8243B04C lwz r11, 4(r4)).
        struct ControllerButtonPayload
        {
            s32 miPadId;
            s32 miButtonId;
        };

        EChangedItem leItemChanged = E_CHANGED_ITEM_COUNT;

        switch (reinterpret_cast<const ControllerButtonPayload*>(lpControllerEvent)->miButtonId)
        {
        case 49: // accept
        {
            const EMenuItemType leMenuItemType = GetCurrentMenuItemType();
            if (leMenuItemType == E_MENU_ITEM_TYPE_ADD_CHECKPOINT)
            {
                if (maiNumCheckpoints[miCurrentRound] < KI_MAX_CHECKPOINTS)
                {
                    for (s32 liCheckpointIndex = maiNumCheckpoints[miCurrentRound] - 1;
                         liCheckpointIndex >= GetCurrentlySelectedCheckpointIndex(); --liCheckpointIndex)
                    {
                        maCheckpointData[liCheckpointIndex + 1].maeSelectedCounty[miCurrentRound] =
                            maCheckpointData[liCheckpointIndex].maeSelectedCounty[miCurrentRound];
                        maCheckpointData[liCheckpointIndex + 1].maStartLightTriggerID[miCurrentRound] =
                            maCheckpointData[liCheckpointIndex].maStartLightTriggerID[miCurrentRound];
                        maCheckpointData[liCheckpointIndex + 1].maLandmarkIndex[miCurrentRound] =
                            maCheckpointData[liCheckpointIndex].maLandmarkIndex[miCurrentRound];

                        if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
                        {
                            maCheckpointData[liCheckpointIndex + 1].maeSelectedCounty[miCurrentRound + 1] =
                                maCheckpointData[liCheckpointIndex].maeSelectedCounty[miCurrentRound + 1];
                            maCheckpointData[liCheckpointIndex + 1].maStartLightTriggerID[miCurrentRound + 1] =
                                maCheckpointData[liCheckpointIndex].maStartLightTriggerID[miCurrentRound + 1];
                            maCheckpointData[liCheckpointIndex + 1].maLandmarkIndex[miCurrentRound + 1] =
                                maCheckpointData[liCheckpointIndex].maLandmarkIndex[miCurrentRound + 1];
                        }
                    }

                    ++maiNumCheckpoints[miCurrentRound];
                    if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
                    {
                        ++maiNumCheckpoints[miCurrentRound + 1];
                    }

                    SelectRandomLandmark(GetCurrentlySelectedCheckpointIndex(), BrnWorld::E_COUNTY_COUNT);
                    SetupMenuText();
                    leItemChanged = E_CHANGED_ITEM_EDIT_NEW_CHECKPOINT;

                    if (maiNumCheckpoints[miCurrentRound] < KI_MAX_CHECKPOINTS)
                    {
                        mDownArrowAnimator.Run(KPC_ARROW_ANIMATION_STATES[1]);
                    }
                }
            }
            else if (leMenuItemType == E_MENU_ITEM_TYPE_DONE)
            {
                leItemChanged = E_CHANGED_ITEM_FINISHED_EDIT;
            }
            else if (leMenuItemType == E_MENU_ITEM_TYPE_START_POINT || leMenuItemType == E_MENU_ITEM_TYPE_CHECKPOINT ||
                     leMenuItemType == E_MENU_ITEM_TYPE_FINISH_POINT)
            {
                leItemChanged = E_CHANGED_ITEM_EDIT_CHECKPOINT;
            }

            GuiAudioTriggerEvent lAudioTrigger;
            lAudioTrigger.Construct(4, "", "B5MenuItem", "");
            mpStateInterface->OutputGuiEvent(lAudioTrigger);
            break;
        }

        case 41: // up
        {
            bool lbChanged = false;
            if (mMenuOptions.HighlightPrevious())
            {
                leItemChanged = E_CHANGED_ITEM_CHECKPOINT;
                mUpArrowAnimator.Run(KPC_ARROW_ANIMATION_STATES[2]);
                lbChanged = true;
            }
            else if (miStartItem > 0)
            {
                --miStartItem;
                SetupMenuText();
                leItemChanged = E_CHANGED_ITEM_CHECKPOINT;
                mUpArrowAnimator.Run(KPC_ARROW_ANIMATION_STATES[2]);
                lbChanged = true;
            }

            if (lbChanged)
            {
                if (GetCurrentlySelectedCheckpointIndex() == 0)
                {
                    mUpArrowAnimator.Run(KPC_ARROW_ANIMATION_STATES[0]);
                }
                mDownArrowAnimator.Run(KPC_ARROW_ANIMATION_STATES[1]);

                GuiAudioTriggerEvent lAudioTrigger;
                lAudioTrigger.Construct(7, "", "MenuToggleDefault", "");
                mpStateInterface->OutputGuiEvent(lAudioTrigger);
            }
            break;
        }

        case 42: // down
        {
            bool lbChanged = false;
            if (mMenuOptions.HighlightNext())
            {
                leItemChanged = E_CHANGED_ITEM_CHECKPOINT;
                mDownArrowAnimator.Run(KPC_ARROW_ANIMATION_STATES[2]);
                lbChanged = true;
            }
            else if ((maiNumCheckpoints[miCurrentRound] < KI_MAX_CHECKPOINTS &&
                      miStartItem + KI_NUM_DISPLAYABLE_CHECKPOINTS < maiNumCheckpoints[miCurrentRound] + 2) ||
                     miStartItem + KI_NUM_DISPLAYABLE_CHECKPOINTS < maiNumCheckpoints[miCurrentRound] + 1)
            {
                ++miStartItem;
                SetupMenuText();
                lbChanged = true;
                leItemChanged = E_CHANGED_ITEM_CHECKPOINT;
                mDownArrowAnimator.Run(KPC_ARROW_ANIMATION_STATES[2]);
            }

            if (lbChanged)
            {
                if ((maiNumCheckpoints[miCurrentRound] < KI_MAX_CHECKPOINTS &&
                     GetCurrentlySelectedCheckpointIndex() == maiNumCheckpoints[miCurrentRound] + 1) ||
                    (maiNumCheckpoints[miCurrentRound] == KI_MAX_CHECKPOINTS &&
                     GetCurrentlySelectedCheckpointIndex() == maiNumCheckpoints[miCurrentRound]))
                {
                    mDownArrowAnimator.Run(KPC_ARROW_ANIMATION_STATES[0]);
                }
                mUpArrowAnimator.Run(KPC_ARROW_ANIMATION_STATES[1]);

                GuiAudioTriggerEvent lAudioTrigger;
                lAudioTrigger.Construct(7, "", "MenuToggleDefault", "");
                mpStateInterface->OutputGuiEvent(lAudioTrigger);
            }
            break;
        }

        case 57: // insert after the current row, or at the add-checkpoint row
        {
            const EMenuItemType leMenuItemType = GetCurrentMenuItemType();
            if (maiNumCheckpoints[miCurrentRound] < KI_MAX_CHECKPOINTS &&
                (leMenuItemType == E_MENU_ITEM_TYPE_CHECKPOINT || leMenuItemType == E_MENU_ITEM_TYPE_ADD_CHECKPOINT ||
                 leMenuItemType == E_MENU_ITEM_TYPE_START_POINT))
            {
                for (s32 liCheckpointIndex = maiNumCheckpoints[miCurrentRound] - 1;
                     liCheckpointIndex >= GetCurrentlySelectedCheckpointIndex(); --liCheckpointIndex)
                {
                    maCheckpointData[liCheckpointIndex + 1].maeSelectedCounty[miCurrentRound] =
                        maCheckpointData[liCheckpointIndex].maeSelectedCounty[miCurrentRound];
                    maCheckpointData[liCheckpointIndex + 1].maStartLightTriggerID[miCurrentRound] =
                        maCheckpointData[liCheckpointIndex].maStartLightTriggerID[miCurrentRound];
                    maCheckpointData[liCheckpointIndex + 1].maLandmarkIndex[miCurrentRound] =
                        maCheckpointData[liCheckpointIndex].maLandmarkIndex[miCurrentRound];

                    if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
                    {
                        maCheckpointData[liCheckpointIndex + 1].maeSelectedCounty[miCurrentRound + 1] =
                            maCheckpointData[liCheckpointIndex].maeSelectedCounty[miCurrentRound + 1];
                        maCheckpointData[liCheckpointIndex + 1].maStartLightTriggerID[miCurrentRound + 1] =
                            maCheckpointData[liCheckpointIndex].maStartLightTriggerID[miCurrentRound + 1];
                        maCheckpointData[liCheckpointIndex + 1].maLandmarkIndex[miCurrentRound + 1] =
                            maCheckpointData[liCheckpointIndex].maLandmarkIndex[miCurrentRound + 1];
                    }
                }

                if (leMenuItemType != E_MENU_ITEM_TYPE_ADD_CHECKPOINT)
                {
                    if (GetCurrentlySelectedCheckpointIndex() - miStartItem + 1 >= KI_NUM_DISPLAYABLE_CHECKPOINTS)
                    {
                        ++miStartItem;
                    }
                    else
                    {
                        mMenuOptions.HighlightIndex(GetCurrentlySelectedCheckpointIndex() - miStartItem + 1);
                    }
                }

                ++maiNumCheckpoints[miCurrentRound];
                if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
                {
                    ++maiNumCheckpoints[miCurrentRound + 1];
                }

                SelectRandomLandmark(GetCurrentlySelectedCheckpointIndex(), BrnWorld::E_COUNTY_COUNT);
                SetupMenuText();
                leItemChanged = E_CHANGED_ITEM_EDIT_NEW_CHECKPOINT;

                if (maiNumCheckpoints[miCurrentRound] == KI_MAX_CHECKPOINTS &&
                    GetCurrentlySelectedCheckpointIndex() == maiNumCheckpoints[miCurrentRound] - 1)
                {
                    mDownArrowAnimator.Run(KPC_ARROW_ANIMATION_STATES[0]);
                }
                else
                {
                    mDownArrowAnimator.Run(KPC_ARROW_ANIMATION_STATES[1]);
                }
            }
            break;
        }

        case 52: // remove a selected checkpoint when at least one other route point remains
        {
            const EMenuItemType leMenuItemType = GetCurrentMenuItemType();
            if (maiNumCheckpoints[miCurrentRound] > 2 && leMenuItemType == E_MENU_ITEM_TYPE_CHECKPOINT)
            {
                for (s32 liCheckpointIndex = GetCurrentlySelectedCheckpointIndex();
                     liCheckpointIndex < maiNumCheckpoints[miCurrentRound] - 1; ++liCheckpointIndex)
                {
                    maCheckpointData[liCheckpointIndex].maeSelectedCounty[miCurrentRound] =
                        maCheckpointData[liCheckpointIndex + 1].maeSelectedCounty[miCurrentRound];
                    maCheckpointData[liCheckpointIndex].maStartLightTriggerID[miCurrentRound] =
                        maCheckpointData[liCheckpointIndex + 1].maStartLightTriggerID[miCurrentRound];
                    maCheckpointData[liCheckpointIndex].maLandmarkIndex[miCurrentRound] =
                        maCheckpointData[liCheckpointIndex + 1].maLandmarkIndex[miCurrentRound];

                    if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
                    {
                        maCheckpointData[liCheckpointIndex].maeSelectedCounty[miCurrentRound + 1] =
                            maCheckpointData[liCheckpointIndex + 1].maeSelectedCounty[miCurrentRound + 1];
                        maCheckpointData[liCheckpointIndex].maStartLightTriggerID[miCurrentRound + 1] =
                            maCheckpointData[liCheckpointIndex + 1].maStartLightTriggerID[miCurrentRound + 1];
                        maCheckpointData[liCheckpointIndex].maLandmarkIndex[miCurrentRound + 1] =
                            maCheckpointData[liCheckpointIndex + 1].maLandmarkIndex[miCurrentRound + 1];
                    }
                }

                --maiNumCheckpoints[miCurrentRound];
                if (mpGuiCache->GetOnlineGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
                {
                    --maiNumCheckpoints[miCurrentRound + 1];
                }

                SetupMenuText();
                leItemChanged = E_CHANGED_ITEM_CHECKPOINT;

                if ((maiNumCheckpoints[miCurrentRound] < KI_MAX_CHECKPOINTS &&
                     GetCurrentlySelectedCheckpointIndex() == maiNumCheckpoints[miCurrentRound] + 2) ||
                    (maiNumCheckpoints[miCurrentRound] == KI_MAX_CHECKPOINTS &&
                     GetCurrentlySelectedCheckpointIndex() == maiNumCheckpoints[miCurrentRound] + 1))
                {
                    mDownArrowAnimator.Run(KPC_ARROW_ANIMATION_STATES[0]);
                }
            }
            break;
        }

        case 51: // randomise the current start / checkpoint / finish
        {
            const EMenuItemType leMenuItemType = GetCurrentMenuItemType();
            if (leMenuItemType == E_MENU_ITEM_TYPE_CHECKPOINT || leMenuItemType == E_MENU_ITEM_TYPE_FINISH_POINT ||
                leMenuItemType == E_MENU_ITEM_TYPE_START_POINT)
            {
                if (GetCurrentMenuItemType() == E_MENU_ITEM_TYPE_FINISH_POINT &&
                    maiNumCheckpoints[miCurrentRound] < KI_MAX_CHECKPOINTS)
                {
                    SelectRandomLandmark(GetCurrentlySelectedCheckpointIndex() - 1, BrnWorld::E_COUNTY_COUNT);
                }
                else
                {
                    SelectRandomLandmark(GetCurrentlySelectedCheckpointIndex(), BrnWorld::E_COUNTY_COUNT);
                }
                leItemChanged = E_CHANGED_ITEM_LANDMARK;
            }
            break;
        }

        default:
            break;
        }

        return leItemChanged;
    }

}

