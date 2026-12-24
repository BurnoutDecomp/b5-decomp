#define CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS // ARTIST 0x823690C0 references 0x82007258.
#include "GameSource/GameState/Progression/BrnProgressionDebugComponent.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/Progression/BrnProgressionDebugComponent.cpp"
#include "GameSource/GameState/Progression/BrnProgressionManager.h"
#include "GameSource/GameState/Progression/BrnProfile.h"
#include "GameSource/GameState/Progression/BrnDerivedCars.h"                       // DerivedCarArray (AddSpecialEventWins)
#include "GameSource/GameState/Progression/BrnProgressionCarData.h"                // CarData
#include "GameSource/GameState/Progression/BrnProgressionRivalData.h"              // RivalData
#include "GameSource/GameState/ModeManager/BrnModeManager.h"                       // GetGameStateModule / mpTriggerQueryManager
#include "GameSource/GameState/BrnGameStateModule.h"                               // GetCurrentCarId / GetCurrentWheelId
#include "GameSource/GameState/TriggerQueryManager/BrnTriggerQueryManager.h"       // GetTrafficData / traffic-light region
#include "GameSource/GameState/AchievementManager/BrnGameStateAchievementManagerBase.h" // Find-all-drive-thrus achievement
#include "GameSource/GameState/StreetData/BrnGameStateStreetManager.h"             // road-rules tallies / street data
#include "GameSource/GameState/Offences/BrnStuntManager.h"                         // GetTotalStuntElementCount
#include "SharedClasses/Progression/BrnProgressionData.h"
#include "SharedClasses/Progression/BrnProgressionRankData.h"
#include "SharedClasses/Progression/BrnTrophyUnlockData.h"
#include "SharedClasses/Progression/BrnRival.h"
#include "SharedClasses/Progression/BrnOpponentData.h"
#include "SharedClasses/StreetData/BrnStreetData.h"
#include "SharedClasses/Trigger/BrnGenericRegion.h"
#include "SharedClasses/Trigger/BrnTriggerData.h"
#include "SharedClasses/Traffic/BrnTrafficDataResourceType.h"                      // TrafficData::GetJunctionLogicBoxForTrafficLight
#include "SharedClasses/Traffic/Junctions/BrnJunctionLogicBox.h"
#include "SharedClasses/World/BrnWorldRegion.h"                                    // WorldRegion::DistrictToString
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsID.h"                                     // CgsIDUnCompress
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                         // gpDebugPrint / gxMessageFilterFlags
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#define CGS_ARTIST_FILE_BRNPROFILE "..\\..\\..\\GameSource\\GameState/Progression/BrnProfile.h"
namespace BrnProgression
{
    namespace
    {
        // Names of the runtime game modes, in GameStateModuleIO::EGameModeType order.
        const s32 KI_GAME_MODE_NAME_COUNT = 18;
        const char* const KAPC_GAME_MODE_NAMES[KI_GAME_MODE_NAME_COUNT] =
        {
            "Offline Race", "Face Off", "Offline Showtime", "Road Rage", "Pursuit", "Burning Route",
            "Eliminator", "Stunt Race", "Survivor", "Traffic Attack", "Online Race", "Online Road Rage",
            "Online Team Stunt run", "Online Burning Home Run", "Online Free-for-all stunt",
            "Online Free Burn Lobby", "Online Showtime", "Online Coop stunt",
        };

        // The text buffer the HUD panels build into.
        const s32 KI_HUD_TEXT_LENGTH = 10240;

        // DWARF cpp:38: the profile event list shows at most this many events, from miEventStartIndex.
        const u32 KI_NUM_EVENT_LINES = 30;

        // Every drive-thru in the world.
        const s32 KI_DRIVE_THRU_COUNT = 35;
    }

    const char* GetModeStringForEventData(RaceEventData::EModeType leEventDataMode)   // DWARF cpp:4, extern
    {
        const u32 luGameMode = static_cast<u32>(ProgressionManager::GetEvent(leEventDataMode));
        if (luGameMode <= static_cast<u32>(KI_GAME_MODE_NAME_COUNT - 1))   // ARTIST 0x82366E58: cmplwi 0x11 / bgt
        {
            return KAPC_GAME_MODE_NAMES[luGameMode];
        }
        if (static_cast<s32>(luGameMode) == -1)
        {
            return "<none>";
        }
        return "<invalid>";
    }

    // X360 0x82371A30. The opening call is the COMDAT-folded base DebugComponent::Construct;
    // the stores and six mode-name entries then follow ARTIST's exact order.
    void ProgressionDebugComponent::Construct(ProgressionManager* lpProgressionManager,
                                              BrnGameState::ModeManager* lpModeManager)
    {
        CgsDev::DebugComponent::Construct();   // ARTIST 0x82371A48 (folded at 0x8284CB38)
        mpProgressionManager = lpProgressionManager;
        mpModeManager = lpModeManager;
        miEventStartIndex = 0;

        mbShowRankData = false;
        mbShowRaceData = false;
        mbShowRivalData = false;
        mbShowProfile = false;
        mbShowProfileEventInfo = false;
        mbShowProfileRivalInfo = false;
        mbShowPlayerOpponents = false;
        mbProfileReadyForDisplay = false;

        miNumberOfRaceWinsToAdd = 1;
        miNumberOfRoadRageWinsToAdd = 1;
        miNumberOfMarkedManWinsToAdd = 1;
        miNumberOfStuntWinsToAdd = 1;
        miNumberOfSpecialEventWinsToAdd = 35;
        miRankToSkipTo = 1;
        miRivalIndex = 1;
        meDebugGameModeType = static_cast<RaceEventData::EModeType>(6);

        for (s32 liModeOption = 0; liModeOption < 6; ++liModeOption)
        {
            maGameModeOptions[liModeOption].miValue = liModeOption;   // ARTIST 0x82371ACC: stored before the GetEvent call
            const s32 liGameMode = ProgressionManager::GetEvent(liModeOption);
            const char* lpcModeName;
            if (static_cast<u32>(liGameMode) <= 0x11u)
            {
                lpcModeName = KAPC_GAME_MODE_NAMES[liGameMode];
            }
            else if (liGameMode == -1)
            {
                lpcModeName = "<none>";
            }
            else
            {
                lpcModeName = "<invalid>";
            }

            maGameModeOptions[liModeOption].mpcName = lpcModeName;
        }
        maGameModeOptions[6].miValue = 6;
        maGameModeOptions[6].mpcName = "DISABLED";
    }

    // X360 0x8235A1C0.
    const char* ProgressionDebugComponent::GetName() const
    {
        return "Progression";
    }

    // ARTIST 8237E910: this=r3, display=r4, mode=r5, colour=r6, name=r7,
    // position=v1. DecFIGS attests the by-value Vector2 declaration.
    void ProgressionDebugComponent::DrawRankAsBar(
        CgsDev::Debug2DImmediateRender* lpDisplay,
        BrnGameState::GameStateModuleIO::EGameModeType leGameModeType,
        CgsDev::RGBA lForeColourRGBA, Vector2 lTop, const char* lpcEventName)
    {
        // DWARF cpp:662..:680.
        const f32 lfCurrentEventRatio = mpProgressionManager->GetProgressionRankForGameModeNormalised(leGameModeType);
        lpDisplay->DrawText(lpcEventName, lTop, 16.0f, rw::RGBA(255, 255, 255, 255), false);

        lTop.SetY(lTop.GetY() + 15.0f);
        char laBuffer[KI_HUD_TEXT_LENGTH];
        CgsDev::StrStream lString(laBuffer, sizeof(laBuffer));
        const s32 liEventDifficulty = static_cast<s32>(lfCurrentEventRatio * 100.0f);
        lString << "\nDifficulty : " << liEventDifficulty << "%\n";
        lpDisplay->DrawText(lString.GetBuffer(), lTop, 16.0f, rw::RGBA(255, 255, 255, 255), false);

        // The bar is 140 wide and 10 high (ARTIST 0x8237EACC / 0x8237EAA4; vperm mask 0x82CDA350 is the Vector2 constructor's).
        lTop.SetY(lTop.GetY() + 15.0f);
        const Vector2 lBottom(lTop.GetX() + 140.0f, lTop.GetY() + 10.0f);
        const CgsDev::RGBA lBackColourRGBA = rw::RGBA(0, 0, 0, 255);
        lpDisplay->DrawHorizontalBar(lTop, lBottom, lfCurrentEventRatio, 1.0f, lForeColourRGBA, lBackColourRGBA);
    }

    // DWARF BrnProgressionDebugComponent.cpp:698.
    static const f32 KF_DEBUG_TEXT_SIZE = 12.0f;   // 0x8202AF1C

    // ARTIST 8235A1D0: append before checking the current character, retain the
    // breaking newline/space, and always publish the final line (including empty).
    void ProgressionDebugComponent::DrawTextWithOffsets(
        CgsDev::Debug2DImmediateRender* lpDisplay, CgsDev::StrStream* lpStream, f32 lfX, f32 lfY)
    {
        // DWARF cpp:707..:715.
        char lacBuffer[4096];
        CgsDev::StrStream lStream(lacBuffer, sizeof(lacBuffer));
        s32 liCharIndex = 0;
        f32 lfYOffset = lfY;
        s32 liCharCount = 0;
        char lcChar = lpStream->GetBuffer()[liCharIndex];
        lStream << lcChar;

        while (lcChar != 0)
        {
            if (lcChar == '\n' || (liCharCount > 128 && lcChar == ' '))
            {
                lpDisplay->DrawText(lStream.GetBuffer(), lfX, lfYOffset, KF_DEBUG_TEXT_SIZE, rw::RGBA(255, 255, 255, 255));
                lStream.Reset();
                lfYOffset += KF_DEBUG_TEXT_SIZE;
                liCharCount = 0;
            }
            ++liCharCount;
            lcChar = lpStream->GetBuffer()[++liCharIndex];
            lStream << lcChar;
        }

        lpDisplay->DrawText(lStream.GetBuffer(), lfX, lfYOffset, KF_DEBUG_TEXT_SIZE, rw::RGBA(255, 255, 255, 255));
        lStream.Reset();
    }

    // X360 0x823A0638. Registration order, captions, ranges, option list and callback owners are
    // reproduced from ARTIST. The registered signed indexes keep the retail bounds.
    void ProgressionDebugComponent::OnActivate()
    {
        RegisterVariable(&mbShowProfile, "Show Profile");
        RegisterVariable(&mbShowProfileEventInfo, "Show Profile Event Info");
        RegisterVariable(&mbShowProfileRivalInfo, "Show Profile Rival Info");
        RegisterVariable(&miEventStartIndex, "Show Profile Event Index");
        RegisterVariable(&mbShowRaceData, "Show Race Data");
        RegisterVariable(&mbShowRivalData, "Show Rival Data");
        RegisterVariable(&mbShowPlayerOpponents, "Show player opponents");

        RegisterFunction(&ProgressionDebugComponent::DiscoverAllEventsCallback, this,
                         "Find All Events");
        RegisterFunction(&ProgressionDebugComponent::FindAllDriveThrusCallback, this,
                         "Find All Drive-Thrus");
        RegisterFunction(&ProgressionDebugComponent::DefeatAllRivalsCallback, this,
                         "Defeat All Rivals");

        RegisterVariable(&miRivalIndex, "Defeat rival");
        SetRange(&miRivalIndex, 1, 34);
        SetSelectCallback(&miRivalIndex, &ProgressionDebugComponent::DefeatRivalCallback, this);

        RegisterVariable(&miNumberOfRaceWinsToAdd, "Add race wins");
        SetRange(&miNumberOfRaceWinsToAdd, 1, 200);
        SetSelectCallback(&miNumberOfRaceWinsToAdd,
                          &ProgressionDebugComponent::AddWinsRaceCallback, this);

        RegisterVariable(&miNumberOfRoadRageWinsToAdd, "Add road rage wins");
        SetRange(&miNumberOfRoadRageWinsToAdd, 1, 200);
        SetSelectCallback(&miNumberOfRoadRageWinsToAdd,
                          &ProgressionDebugComponent::AddWinsRoadRageCallback, this);

        RegisterVariable(&miNumberOfStuntWinsToAdd, "Add stunt wins");
        SetRange(&miNumberOfStuntWinsToAdd, 1, 200);
        SetSelectCallback(&miNumberOfStuntWinsToAdd,
                          &ProgressionDebugComponent::AddWinsStuntCallback, this);

        RegisterVariable(&miNumberOfMarkedManWinsToAdd, "Add marked man wins");
        SetRange(&miNumberOfMarkedManWinsToAdd, 1, 200);
        SetSelectCallback(&miNumberOfMarkedManWinsToAdd,
                          &ProgressionDebugComponent::AddWinsMarkedManCallback, this);

        RegisterVariable(&miNumberOfSpecialEventWinsToAdd, "Add special event wins");
        SetRange(&miNumberOfSpecialEventWinsToAdd, 1, 200);
        SetSelectCallback(&miNumberOfSpecialEventWinsToAdd,
                          &ProgressionDebugComponent::AddSpecialEventWinsCallback, this);

        RegisterFunction(&ProgressionDebugComponent::ClearMedalsCallback, this,
                         "Remove all wins");

        RegisterVariable(&miRankToSkipTo, "Skip To Rank");
        SetRange(&miRankToSkipTo, 0,
                 static_cast<s32>(mpProgressionManager->GetProgressionData()->GetProgressionRankCount()));
        SetSelectCallback(&miRankToSkipTo,
                          &ProgressionDebugComponent::SkipToProgressionRankCallback, this);

        RegisterVariable(reinterpret_cast<s32*>(&meDebugGameModeType), "Set Game Mode Type");
        SetRange(reinterpret_cast<s32*>(&meDebugGameModeType), 0, 6);
        SetOptions(reinterpret_cast<s32*>(&meDebugGameModeType), maGameModeOptions);

        RegisterFunction(&ProgressionDebugComponent::UnlockAllCarsCallBack, this,
                         "Unlock All Cars");
        RegisterFunction(&ProgressionDebugComponent::GetToOneWinBelowBurnoutLicenseCallBack,
                         this, "Pre Burnout License");
        RegisterFunction(&ProgressionDebugComponent::GetToOneWinBelowEliteLicenseCallBack,
                         this, "Pre Elite License (Race Event)");
        RegisterFunction(&ProgressionDebugComponent::GetToOneWinBelowEliteBRLicenseCallBack,
                         this, "Pre Elite License (Burning Route)");
    }

    void ProgressionDebugComponent::AddEventWinsForProfileEvents(
        s32 liNumWinsToAdd, RaceEventData::EModeType leModeType)
    {
        Profile* lpProfile = &mpProgressionManager->mProfile;
        CGS_ASSERT_AT(lpProfile, "lpProfile", CGS_ARTIST_FILE, 862);

        // ARTIST 0x82371BC8..0x82371D40: the index is unsigned (cmplw) and the mode is compared as a word (0x82371C7C).
        s32 liWinsAddedSoFar = 0;
        for (u32 liEvent = 0; liEvent < static_cast<u32>(lpProfile->miEventCount); ++liEvent)
        {
            CGS_ASSERT_AT(liEvent < static_cast<u32>(lpProfile->miEventCount),
                       "luIndex < static_cast<uint32_t>(miEventCount)", CGS_ARTIST_FILE_BRNPROFILE, 3004);
            ProfileEvent* lpEvent = &lpProfile->maEvents[liEvent];
            const u32 luEventID = lpEvent->GetID();
            const RaceEventData* lpRaceEventData =
                mpProgressionManager->GetProgressionData()->FindOfflineEvent(luEventID);
            CGS_ASSERT_AT(lpRaceEventData, "lpRaceEventData", CGS_ARTIST_FILE, 874);

            if (static_cast<RaceEventData::EModeType>(lpRaceEventData->GetMode()) == leModeType)
            {
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "Adding event: " << liWinsAddedSoFar << "\n";
                }

                --liNumWinsToAdd;
                ++liWinsAddedSoFar;
                lpEvent->EnableFlags(static_cast<u16>(ProfileEvent::E_FLAG_DISCOVERED |
                                                     ProfileEvent::E_FLAG_RANK_WIN));
                if (liNumWinsToAdd == 0)
                {
                    break;
                }
            }
        }
    }

    // X360 0x82396420. The rank-fix pass follows every individual Profile win update.
    void ProgressionDebugComponent::AddRaceWins()
    {
        // DWARF _compile/BrnGameStateUnity.cpp:13980 lists lpProfile and liNumWins, then
        // GetProfile, AddToMedalCountFromTheStart, RequestMedalUpdate, and a second GetProfile
        // before AddWinForGameMode: the loop re-reads the profile through the manager (ARTIST
        // reloads 0x10(this) each pass, 0x823964A0).
        Profile* lpProfile = mpProgressionManager->GetProfile();
        s32 liNumWins;
        CGS_ASSERT_AT(lpProfile, "lpProfile", CGS_ARTIST_FILE, 752);
        lpProfile->AddToMedalCountFromTheStart();
        mpProgressionManager->RequestMedalUpdate();

        for (liNumWins = 0; liNumWins < miNumberOfRaceWinsToAdd; ++liNumWins)
        {
            mpProgressionManager->GetProfile()->AddWinForGameMode(BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_RACE);
            mpProgressionManager->FixGameModeRanks();
        }

        AddEventWinsForProfileEvents(miNumberOfRaceWinsToAdd, RaceEventData::E_MODE_RACE);
    }

    // X360 0x82396500.
    void ProgressionDebugComponent::AddRoadRageWins()
    {
        // Same DWARF shape as AddRaceWins (_compile/BrnGameStateUnity.cpp:13959).
        Profile* lpProfile = mpProgressionManager->GetProfile();
        s32 liNumWins;
        CGS_ASSERT_AT(lpProfile, "lpProfile", CGS_ARTIST_FILE, 780);
        lpProfile->AddToMedalCountFromTheStart();
        mpProgressionManager->RequestMedalUpdate();

        for (liNumWins = 0; liNumWins < miNumberOfRoadRageWinsToAdd; ++liNumWins)
        {
            mpProgressionManager->GetProfile()->AddWinForGameMode(BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE);
            mpProgressionManager->FixGameModeRanks();
        }

        AddEventWinsForProfileEvents(miNumberOfRoadRageWinsToAdd, RaceEventData::E_MODE_ROAD_RAGE);
    }

    // X360 0x823965E0.
    void ProgressionDebugComponent::AddMarkedManWins()
    {
        // Same DWARF shape as AddRaceWins (_compile/BrnGameStateUnity.cpp:13938).
        Profile* lpProfile = mpProgressionManager->GetProfile();
        s32 liNumWins;
        CGS_ASSERT_AT(lpProfile, "lpProfile", CGS_ARTIST_FILE, 807);
        lpProfile->AddToMedalCountFromTheStart();
        mpProgressionManager->RequestMedalUpdate();

        for (liNumWins = 0; liNumWins < miNumberOfMarkedManWinsToAdd; ++liNumWins)
        {
            mpProgressionManager->GetProfile()->AddWinForGameMode(BrnGameState::GameStateModuleIO::E_MODE_MARKED_MAN);
            mpProgressionManager->FixGameModeRanks();
        }

        AddEventWinsForProfileEvents(miNumberOfMarkedManWinsToAdd, RaceEventData::E_MODE_SURVIVOR);
    }

    // X360 0x823966C0.
    void ProgressionDebugComponent::AddStuntWins()
    {
        // Same DWARF shape as AddRaceWins (_compile/BrnGameStateUnity.cpp:13917).
        Profile* lpProfile = mpProgressionManager->GetProfile();
        s32 liNumWins;
        CGS_ASSERT_AT(lpProfile, "lpProfile", CGS_ARTIST_FILE, 833);
        lpProfile->AddToMedalCountFromTheStart();
        mpProgressionManager->RequestMedalUpdate();

        for (liNumWins = 0; liNumWins < miNumberOfStuntWinsToAdd; ++liNumWins)
        {
            mpProgressionManager->GetProfile()->AddWinForGameMode(BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK);
            mpProgressionManager->FixGameModeRanks();
        }

        AddEventWinsForProfileEvents(miNumberOfStuntWinsToAdd, RaceEventData::E_MODE_STUNT_ATTACK);
    }

    // X360 0x8237EB58. Pass the original "already seen" sequence kind for every rival.
    void ProgressionDebugComponent::DefeatAllRivals()
    {
        // ARTIST 0x8237EB9C..0x8237EBB0 re-reads the progression data and rival count.
        for (s32 liRivalIndex = 0;
             liRivalIndex < mpProgressionManager->mpProgressionData->GetRivalCount();
             ++liRivalIndex)
        {
            mpProgressionManager->DefeatRivalAndUnlockCar(liRivalIndex, E_UNLOCK_SEQUENCE_TYPE_NONE);
        }
    }

    // X360 0x8239A240. FindAllDriveThrus deliberately sends all five final trophy checks even
    // when the trigger table contains no newly discovered drive-thrus.
    void ProgressionDebugComponent::FindAllDriveThrus()
    {
        const BrnTrigger::TriggerData* lpTriggerData =
            static_cast<const BrnTrigger::TriggerData*>(mpProgressionManager->mpTriggerData);

        for (s32 liTriggerIndex = 0;
             liTriggerIndex < lpTriggerData->GetGenericRegionCount();
             ++liTriggerIndex)
        {
            const BrnTrigger::GenericRegion* lpGenericRegion =
                lpTriggerData->GetGenericRegion(liTriggerIndex);
            if (lpGenericRegion->IsDriveThru())
            {
                // ProgressionManager::OnDriveThru with no action queue, inlined (ARTIST 0x8239A300..0x8239A3C4: the manager stays
                // in r29 across the calls and the autosave block is gone).
                mpProgressionManager->OnDriveThru(lpGenericRegion->GetId(), lpGenericRegion->GetType(), 0);
            }
        }

        mpProgressionManager->OnTrophyUnlock(TrophyUnlockData::E_UNLOCKTYPE_FIND_ALL_PAINTSHOPS);
        mpProgressionManager->OnTrophyUnlock(TrophyUnlockData::E_UNLOCKTYPE_FIND_ALL_GASSTATIONS);
        mpProgressionManager->OnTrophyUnlock(TrophyUnlockData::E_UNLOCKTYPE_FIND_ALL_JUNKYARDS);
        mpProgressionManager->OnTrophyUnlock(TrophyUnlockData::E_UNLOCKTYPE_FIND_ALL_BODYSHOPS);
        mpProgressionManager->OnTrophyUnlock(TrophyUnlockData::E_UNLOCKTYPE_FIND_ALL_DRIVE_THRUS);
    }

    // X360 0x8237E790. Only colour-alt and silver entries are unlocked; their parent cars are
    // added only when the Profile does not already contain them.
    void ProgressionDebugComponent::UnlockAllCars()
    {
        // ARTIST 0x8237E8E8..0x8237E8F4 reloads the vehicle list for the loop bound.
        for (s32 liCurrentVehicle = 0;
             liCurrentVehicle < mpProgressionManager->mpVehicleList->GetVehicleCount();
             ++liCurrentVehicle)
        {
            const BrnResource::VehicleListEntry* lpVehicleListEntry =
                mpProgressionManager->mpVehicleList->GetVehicleData(liCurrentVehicle);
            CGS_ASSERT_AT(lpVehicleListEntry != NULL, "lpVehicleListEntry != NULL", CGS_ARTIST_FILE, 375);

            if (lpVehicleListEntry->GetLiveryType() != BrnResource::VehicleListEntry::E_LIVERY_TYPE_COLOUR_ALT &&
                lpVehicleListEntry->GetLiveryType() != BrnResource::VehicleListEntry::E_LIVERY_TYPE_SILVER)
            {
                continue;
            }

            CarData* lpCarData = mpProgressionManager->AddCar(
                lpVehicleListEntry->GetId(), CarData::E_UNLOCK_TYPE_GOLD_SILVER);
            CGS_ASSERT_AT(lpCarData != NULL, "lpCarData != NULL", CGS_ARTIST_FILE, 381);
            lpCarData->SetUnlockSequenceAlreadyShown();

            if (mpProgressionManager->mProfile.FindCar(lpVehicleListEntry->GetParentId()) == NULL)
            {
                CarData* lpParentCarData = mpProgressionManager->AddCar(
                    lpVehicleListEntry->GetParentId(), CarData::E_UNLOCK_TYPE_GOLD_SILVER);
                CGS_ASSERT_AT(lpParentCarData != NULL, "lpParentCarData != NULL", CGS_ARTIST_FILE, 387);
                lpParentCarData->SetUnlockSequenceAlreadyShown();
            }
        }
    }

    // X360 0x8237E690. Rank indexes start at one and stop before rank-1; each missing authored
    // free car is added as a gift and receives the console's 0.85 unlock deformation.
    void ProgressionDebugComponent::UnlockGiftCarsUpToRank(s32 liTargetRank)
    {
        for (s32 liCurrentRank = 1; liCurrentRank < liTargetRank - 1; ++liCurrentRank)
        {
            const CgsID lCarUnlockID = mpProgressionManager->mpProgressionData
                ->GetProgressionRankData(static_cast<u32>(liCurrentRank))->GetFreeCarForRankUpID();

            if (mpProgressionManager->mProfile.FindCar(lCarUnlockID) == NULL)
            {
                CarData* lpCarData = mpProgressionManager->AddCar(
                    lCarUnlockID, CarData::E_UNLOCK_TYPE_GIFT);
                lpCarData->SetUnlockDeformationAmount(
                    ProgressionManager::KF_PROGRESSION_UNLOCK_RIVAL_DEFORM_AMOUNT); // ARTIST 0x82029BB8.
            }
        }
    }

    // X360 0x8239E4E0. The rank is narrowed to the signed byte the manager consumes; the two
    // trailing stores clear the manager's rank-up latch and newly-unlocked-car id.
    void ProgressionDebugComponent::SkipToProgressionRank()
    {
        const s32 liCurrentRank = mpProgressionManager->mi8ProgressionRank;
        if (miRankToSkipTo != liCurrentRank)
        {
            if (miRankToSkipTo < liCurrentRank)
            {
                mpProgressionManager->DEBUG_ClearMedals();
            }
            mpProgressionManager->UnlockToProgressionRank(
                static_cast<s8>(miRankToSkipTo), 0);
            mpProgressionManager->CheckForSpecialCarUnlocks();
        }

        mpProgressionManager->ClearRankUpCache();   // DWARF call list (ProgressionManager.h:586)
    }

    // X360 0x8239E418.
    void ProgressionDebugComponent::GetToOneWinBelowBurnoutLicense()
    {
        mpProgressionManager->DEBUG_ClearMedals();
        mpProgressionManager->UnlockToProgressionRank(4, 0);
        mpProgressionManager->CheckForSpecialCarUnlocks();
        mpProgressionManager->ClearRankUpCache();   // DWARF call list (ProgressionManager.h:586)

        miNumberOfRaceWinsToAdd = 14;
        AddRaceWins();
        miNumberOfRaceWinsToAdd = 0;
        miNumberOfRoadRageWinsToAdd = 10;
        AddRoadRageWins();
        miNumberOfRoadRageWinsToAdd = 0;
        miNumberOfMarkedManWinsToAdd = 10;
        AddMarkedManWins();
        miNumberOfMarkedManWinsToAdd = 0;
        miNumberOfStuntWinsToAdd = 5;
        AddStuntWins();
        miNumberOfStuntWinsToAdd = 0;
        UnlockGiftCarsUpToRank(4);
    }

    // X360 0x8239E300.
    void ProgressionDebugComponent::GetToOneWinBelowEliteLicense()
    {
        mpProgressionManager->DEBUG_ClearMedals();
        mpProgressionManager->UnlockToProgressionRank(5, 0);
        mpProgressionManager->CheckForSpecialCarUnlocks();
        mpProgressionManager->ClearRankUpCache();   // DWARF call list (ProgressionManager.h:586)

        miNumberOfRaceWinsToAdd = 39;
        AddRaceWins();
        miNumberOfRaceWinsToAdd = 0;
        miNumberOfRoadRageWinsToAdd = 16;
        AddRoadRageWins();
        miNumberOfRoadRageWinsToAdd = 0;
        miNumberOfMarkedManWinsToAdd = 15;
        AddMarkedManWins();
        miNumberOfMarkedManWinsToAdd = 0;
        miNumberOfStuntWinsToAdd = 14;
        AddStuntWins();
        miNumberOfStuntWinsToAdd = 0;
        miNumberOfSpecialEventWinsToAdd = 35;
        AddSpecialEventWins();
        miNumberOfSpecialEventWinsToAdd = 0;
        UnlockGiftCarsUpToRank(5);

        Profile& lrProfile = mpProgressionManager->mProfile;
        for (s32 liEvent = 0; liEvent < lrProfile.miEventCount; ++liEvent)
        {
            ProfileEvent& lrEvent = lrProfile.maEvents[liEvent];
            lrEvent.EnableFlags(ProfileEvent::E_FLAG_DISCOVERED);
        }
    }

    // X360 0x8239E1E8.
    void ProgressionDebugComponent::GetToOneWinBelowEliteLicenseBR()
    {
        mpProgressionManager->DEBUG_ClearMedals();
        mpProgressionManager->UnlockToProgressionRank(5, 0);
        mpProgressionManager->CheckForSpecialCarUnlocks();
        mpProgressionManager->ClearRankUpCache();   // DWARF call list (ProgressionManager.h:586)

        miNumberOfRaceWinsToAdd = 40;
        AddRaceWins();
        miNumberOfRaceWinsToAdd = 0;
        miNumberOfRoadRageWinsToAdd = 16;
        AddRoadRageWins();
        miNumberOfRoadRageWinsToAdd = 0;
        miNumberOfMarkedManWinsToAdd = 15;
        AddMarkedManWins();
        miNumberOfMarkedManWinsToAdd = 0;
        miNumberOfStuntWinsToAdd = 14;
        AddStuntWins();
        miNumberOfStuntWinsToAdd = 0;
        miNumberOfSpecialEventWinsToAdd = 34;
        AddSpecialEventWins();
        miNumberOfSpecialEventWinsToAdd = 0;
        UnlockGiftCarsUpToRank(5);

        Profile& lrProfile = mpProgressionManager->mProfile;
        for (s32 liEvent = 0; liEvent < lrProfile.miEventCount; ++liEvent)
        {
            ProfileEvent& lrEvent = lrProfile.maEvents[liEvent];
            lrEvent.EnableFlags(ProfileEvent::E_FLAG_DISCOVERED);
        }
    }

    void ProgressionDebugComponent::DiscoverAllEventsCallback(void* lpUserData)
    {
        ProgressionDebugComponent* lpThis =
            static_cast<ProgressionDebugComponent*>(lpUserData);
        Profile& lrProfile = lpThis->mpProgressionManager->mProfile;
        for (s32 liEvent = 0; liEvent < lrProfile.miEventCount; ++liEvent)
        {
            ProfileEvent& lrEvent = lrProfile.maEvents[liEvent];
            lrEvent.EnableFlags(ProfileEvent::E_FLAG_DISCOVERED);
        }
    }

    void ProgressionDebugComponent::FindAllDriveThrusCallback(void* lpUserData)
    {
        static_cast<ProgressionDebugComponent*>(lpUserData)->FindAllDriveThrus();
    }

    void ProgressionDebugComponent::DefeatAllRivalsCallback(void* lpUserData)
    {
        static_cast<ProgressionDebugComponent*>(lpUserData)->DefeatAllRivals();
    }

    void ProgressionDebugComponent::DefeatRivalCallback(void*, void* lpUserData)
    {
        ProgressionDebugComponent* lpThis =
            static_cast<ProgressionDebugComponent*>(lpUserData);
        lpThis->mpProgressionManager->DefeatRivalAndUnlockCar(
            lpThis->miRivalIndex - 1, E_UNLOCK_SEQUENCE_TYPE_NONE);
    }

    void ProgressionDebugComponent::AddWinsRaceCallback(void*, void* lpUserData)
    {
        static_cast<ProgressionDebugComponent*>(lpUserData)->AddRaceWins();
    }

    void ProgressionDebugComponent::AddWinsRoadRageCallback(void*, void* lpUserData)
    {
        static_cast<ProgressionDebugComponent*>(lpUserData)->AddRoadRageWins();
    }

    void ProgressionDebugComponent::AddWinsStuntCallback(void*, void* lpUserData)
    {
        static_cast<ProgressionDebugComponent*>(lpUserData)->AddStuntWins();
    }

    void ProgressionDebugComponent::AddWinsMarkedManCallback(void*, void* lpUserData)
    {
        static_cast<ProgressionDebugComponent*>(lpUserData)->AddMarkedManWins();
    }

    void ProgressionDebugComponent::AddSpecialEventWinsCallback(void*, void* lpUserData)
    {
        static_cast<ProgressionDebugComponent*>(lpUserData)->AddSpecialEventWins();
    }

    void ProgressionDebugComponent::ClearMedalsCallback(void* lpUserData)
    {
        static_cast<ProgressionDebugComponent*>(lpUserData)->mpProgressionManager->DEBUG_ClearMedals();
    }

    void ProgressionDebugComponent::SkipToProgressionRankCallback(void*, void* lpUserData)
    {
        static_cast<ProgressionDebugComponent*>(lpUserData)->SkipToProgressionRank();
    }

    void ProgressionDebugComponent::UnlockAllCarsCallBack(void* lpUserData)
    {
        static_cast<ProgressionDebugComponent*>(lpUserData)->UnlockAllCars();
    }

    void ProgressionDebugComponent::GetToOneWinBelowBurnoutLicenseCallBack(void* lpUserData)
    {
        static_cast<ProgressionDebugComponent*>(lpUserData)->GetToOneWinBelowBurnoutLicense();
    }

    void ProgressionDebugComponent::GetToOneWinBelowEliteLicenseCallBack(void* lpUserData)
    {
        static_cast<ProgressionDebugComponent*>(lpUserData)->GetToOneWinBelowEliteLicense();
    }

    void ProgressionDebugComponent::GetToOneWinBelowEliteBRLicenseCallBack(void* lpUserData)
    {
        static_cast<ProgressionDebugComponent*>(lpUserData)->GetToOneWinBelowEliteLicenseBR();
    }

    // The profile panel (completion, spawn and current car, rank, per-mode wins and ranks, road
    // rules, stunt elements, rivals, drive-thrus, events), the rank bars, the profile's events and
    // optionally its rivals; then, each behind its toggle, the event junctions, the rival roster
    // and the car opponent sets. "Par Time Trail Road Rules" reads the show-time tally as well.
    void ProgressionDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        if (mbShowProfile)
        {
            const Profile* lpProfile = &mpProgressionManager->mProfile;

            char laBuffer[KI_HUD_TEXT_LENGTH];
            CgsDev::StrStream lString(laBuffer, sizeof(laBuffer));

            char lacSpawnCarName[KI_CGSID_STRING_LEN];
            char lacSpawnWheelName[KI_CGSID_STRING_LEN];
            char lacCurrentCarName[KI_CGSID_STRING_LEN];
            char lacCurrentWheelName[KI_CGSID_STRING_LEN];
            CgsIDUnCompress(lpProfile->GetSpawnCarId(), lacSpawnCarName);
            CgsIDUnCompress(lpProfile->GetSpawnWheelId(), lacSpawnWheelName);
            CgsIDUnCompress(mpModeManager->GetGameStateModule()->GetCurrentCarId(), lacCurrentCarName);
            CgsIDUnCompress(mpModeManager->GetGameStateModule()->GetCurrentWheelId(), lacCurrentWheelName);

            lString << "Completion: " << mpProgressionManager->ComputeCompletionPercentage() << "%\n";
            lString << "Car to spawn in on boot: " << lacSpawnCarName << "\n";
            lString << "Wheels to spawn in on boot: " << lacSpawnWheelName << "\n";
            lString << "Current Car: " << lacCurrentCarName << "\n";
            lString << "Current Wheels: " << lacCurrentWheelName << "\n";

            if (mpProgressionManager->PlayerHasFinishedLastRank())
            {
                lString << "Final rank complete\n";
            }
            else
            {
                lString << "Current Rank: " << static_cast<s32>(mpProgressionManager->GetProgressionRank()) << "\n";
            }

            // Every value is read through the manager again (ARTIST 0x8238B640, 0x8238B684, ...).
            lString << "\n Race wins: " << mpProgressionManager->mProfile.GetNumWinsForGameMode(BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_RACE) << "\n";
            lString << "Road Rage wins: " << mpProgressionManager->mProfile.GetNumWinsForGameMode(BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE) << "\n";
            lString << "Stunt Attack wins: " << mpProgressionManager->mProfile.GetNumWinsForGameMode(BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK) << "\n";
            lString << "Marked Man wins: " << mpProgressionManager->mProfile.GetNumWinsForGameMode(BrnGameState::GameStateModuleIO::E_MODE_MARKED_MAN) << "\n";
            lString << "\n Event Rank Race wins: " << mpProgressionManager->mProfile.GetNumRankWinsForGameMode(BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_RACE) << "\n";
            lString << "Event Rank Road Rage wins: " << mpProgressionManager->mProfile.GetNumRankWinsForGameMode(BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE) << "\n";
            lString << "Event Rank Stunt Attack wins: " << mpProgressionManager->mProfile.GetNumRankWinsForGameMode(BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK) << "\n";
            lString << "Event Rank Marked Man wins: " << mpProgressionManager->mProfile.GetNumRankWinsForGameMode(BrnGameState::GameStateModuleIO::E_MODE_MARKED_MAN) << "\n";

            lString << "\n Race rank: " << static_cast<s32>(mpProgressionManager->GetProgressionRankForGameMode(
                BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_RACE)) << "\n";
            lString << "Road Rage rank: " << static_cast<s32>(mpProgressionManager->GetProgressionRankForGameMode(
                BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE)) << "\n";
            lString << "Stunt Attack rank: " << static_cast<s32>(mpProgressionManager->GetProgressionRankForGameMode(
                BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK)) << "\n";
            lString << "Marked Man rank: " << static_cast<s32>(mpProgressionManager->GetProgressionRankForGameMode(
                BrnGameState::GameStateModuleIO::E_MODE_MARKED_MAN)) << "\n";

            lString << "\nPar Show Time Road Rules: " << mpProgressionManager->mpStreetManager->GetNumberOfParShowTimeRoadsRuledByLocalPlayer() << "\n";
            lString << "Par Time Trail Road Rules: " << mpProgressionManager->mpStreetManager->GetNumberOfParShowTimeRoadsRuledByLocalPlayer() << "\n";
            lString << "Road Count: " << mpProgressionManager->mpStreetManager->GetStreetData()->GetRoadCount() << "\n";

            lString << "\nBillBoards done: " << mpProgressionManager->mProfile.GetStuntElementCount(BrnGameState::E_STUNT_ELEMENT_TYPE_BILLBOARD) << "\n";
            lString << "BillBoards count: "
                    << mpProgressionManager->mpStuntManager->GetTotalStuntElementCount(BrnGameState::E_STUNT_ELEMENT_TYPE_BILLBOARD) << "\n";
            lString << "Jumps done: " << mpProgressionManager->mProfile.GetStuntElementCount(BrnGameState::E_STUNT_ELEMENT_TYPE_JUMP) << "\n";
            lString << "Jumps count: "
                    << mpProgressionManager->mpStuntManager->GetTotalStuntElementCount(BrnGameState::E_STUNT_ELEMENT_TYPE_JUMP) << "\n";
            lString << "Smashes done: " << mpProgressionManager->mProfile.GetStuntElementCount(BrnGameState::E_STUNT_ELEMENT_TYPE_SMASH) << "\n";
            lString << "Smashes count: "
                    << mpProgressionManager->mpStuntManager->GetTotalStuntElementCount(BrnGameState::E_STUNT_ELEMENT_TYPE_SMASH) << "\n";

            lString << "\nTrue Number Of Rivals : " << mpProgressionManager->GetTrueNumberOfRivals() << "\n";
            lString << "Number Of Beaten Rivals : " << mpProgressionManager->GetNumberOfBeatenRivals() << "\n";
            lString << "\nDrive Thru Count : " << KI_DRIVE_THRU_COUNT << "\n";
            lString << "Drive Thrus Found : " << mpProgressionManager->mProfile.GetDriveThrusFound() << "\n";

            lString << "\nDiscovered Events : " << mpProgressionManager->mProfile.GetDiscoveredEventsCount() << "\n";
            lString << "Event Count : " << mpProgressionManager->mProfile.GetEventCount() << "\n";

            DrawTextWithOffsets(lpDisplay, &lString, 60.0f, 40.0f);

            // DWARF cpp:545..:549: the four bars sit 50 apart.
            const f32 lfTopX   = 1000.0f;   // 0x82009E10
            const f32 lfTopY   = 250.0f;    // 0x82004A24
            const f32 lfOffset = 50.0f;     // 0x820138DC
            Vector2 lTop(lfTopX, lfTopY);
            DrawRankAsBar(lpDisplay, BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_RACE, rw::RGBA(0, 0, 255, 255), lTop, "RACE");
            lTop.SetY(lTop.GetY() + lfOffset);
            DrawRankAsBar(lpDisplay, BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE, rw::RGBA(255, 0, 0, 255), lTop, "ROAD RAGE");
            lTop.SetY(lTop.GetY() + lfOffset);
            DrawRankAsBar(lpDisplay, BrnGameState::GameStateModuleIO::E_MODE_MARKED_MAN, rw::RGBA(255, 255, 0, 255), lTop, "MARKED MAN");
            lTop.SetY(lTop.GetY() + lfOffset);
            DrawRankAsBar(lpDisplay, BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK, rw::RGBA(0, 255, 0, 255), lTop, "STUNT RUN");

            RenderProfileEvents(lpDisplay, lpProfile);
            if (mbShowProfileRivalInfo)
            {
                RenderProfileRivals(lpDisplay, lpProfile);
            }
        }

        if (mbShowRaceData)
        {
            RenderRaceEvents(lpDisplay);
        }

        if (mbShowRivalData)
        {
            // DWARF cpp:579..:582.
            char laBuffer[KI_HUD_TEXT_LENGTH];
            CgsDev::StrStream lString(laBuffer, sizeof(laBuffer));
            s32 liRivalIndex;
            const f32 lfYOffset = 46.0f;   // 0x8203183C
            lString.Reset();
            lString << "Rivals:\n";
            lpDisplay->DrawText(lString.GetBuffer(), 32.0f /* 0x82013FA8 */, lfYOffset, KF_DEBUG_TEXT_SIZE, rw::RGBA(255, 255, 255, 255));

            for (liRivalIndex = 0; liRivalIndex < mpProgressionManager->mpProgressionData->GetRivalCount(); ++liRivalIndex)
            {
                const Rival* lpRival = mpProgressionManager->mpProgressionData->GetRival(liRivalIndex);

                char lacCarName[KI_CGSID_STRING_LEN];
                CgsIDUnCompress(lpRival->GetCarId(), lacCarName);
                lString << "   " << lpRival->GetName() << ", CarID: " << lacCarName;
                lString << ", District: " << BrnWorld::WorldRegion::DistrictToString(lpRival->GetDistrict()) << "\n";
            }

            DrawTextWithOffsets(lpDisplay, &lString, 60.0f, 40.0f);
        }

        if (mbShowPlayerOpponents)
        {
            for (u32 luCarIndex = 0; luCarIndex < mpProgressionManager->GetProgressionData()->muCarOpponentsCount; ++luCarIndex)
            {
                // DWARF cpp:611..:614.
                const CarOpponentSet* lpCarOpponentSet =
                    &mpProgressionManager->GetProgressionData()->GetCarOpponentSets()[luCarIndex];

                CgsDev::SimpleStrStream lSimpleStrStream;
                char lCgsIDString[KI_CGSID_STRING_LEN];
                CgsIDUnCompress(lpCarOpponentSet->GetPlayerCarId(), lCgsIDString);
                lSimpleStrStream << lCgsIDString;
                lSimpleStrStream << " (";
                for (s32 liOpponentIndex = 0; liOpponentIndex < lpCarOpponentSet->GetOpponentCount(); ++liOpponentIndex)
                {
                    CGS_ASSERT_AT(liOpponentIndex >= 0 && liOpponentIndex < lpCarOpponentSet->GetOpponentCount(),
                               "liCarOpponentIndex >= 0 && liCarOpponentIndex < miOpponentCount", "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\progression\\BrnOpponentData.h", 224);
                    CgsIDUnCompress(lpCarOpponentSet->GetCarOpponent(liOpponentIndex)->GetCarId(), lCgsIDString);
                    lSimpleStrStream << lCgsIDString;
                    lSimpleStrStream << " ";
                }
                lSimpleStrStream << ")";

                lpDisplay->DrawText(lSimpleStrStream.GetBuffer(), 100.0f /* 0x820049E0 */,
                              static_cast<f32>(luCarIndex) * 20.0f + 100.0f, 16.0f, rw::RGBA(255, 255, 255, 255));
            }
        }
    }

    // One cheat-awarded special event per call to the count: every discovered special event gets
    // its car family unlocked and its event marked won, until the requested number is spent.
    void ProgressionDebugComponent::AddSpecialEventWins()
    {
        Profile* lpProfile = &mpProgressionManager->mProfile;
        CGS_ASSERT_AT(lpProfile, "lpProfile", CGS_ARTIST_FILE, 908);

        ++lpProfile->muMedalCountFromTheStart;
        mpProgressionManager->mbPlayerMedalsUpdateRequired = true;
        DefeatAllRivals();

        s32 liNumWinsToAdd = miNumberOfSpecialEventWinsToAdd;
        s32 liWinsAddedSoFar = 0;

        for (u32 liEvent = 0; liEvent < static_cast<u32>(lpProfile->miEventCount); ++liEvent)
        {
            CGS_ASSERT_AT(liEvent < static_cast<u32>(lpProfile->miEventCount), "luIndex < static_cast<uint32_t>(miEventCount)", CGS_ARTIST_FILE_BRNPROFILE, 3004);
            ProfileEvent* lpEvent = &lpProfile->maEvents[liEvent];
            const u32 luEventID = lpEvent->GetID();

            const RaceEventData* lpRaceEventData =
                mpProgressionManager->GetProgressionData()->FindOfflineEvent(luEventID);
            CGS_ASSERT_AT(lpRaceEventData, "lpRaceEventData", CGS_ARTIST_FILE, 930);   // ARTIST 0x8238C77C

            if (!lpRaceEventData->IsSpecialEvent())
            {
                continue;
            }

            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "Adding event: " << liWinsAddedSoFar << "\n";
            }

            const CgsID lPlayerCarCgsID = lpRaceEventData->GetSpecialEventCarId();
            ++liWinsAddedSoFar;
            CGS_ASSERT_AT(lPlayerCarCgsID != 0, "lPlayerCarCgsID != kCGSID_NULL", CGS_ARTIST_FILE, 940);

            DerivedCarArray lDerivedCarArray;
            mpProgressionManager->GetDerivedPatternVehicleCollection(lPlayerCarCgsID, lDerivedCarArray);
            mpProgressionManager->UnlockDerivedCarCollection(lDerivedCarArray);

            lpEvent->SetFlags(static_cast<u16>(lpEvent->GetFlags() | ProfileEvent::E_FLAG_DISCOVERED |
                                              ProfileEvent::E_FLAG_RANK_WIN | ProfileEvent::E_FLAG_WON_SPECIAL_EVENT_BEFORE));

            for (u32 liIndex = 0; liIndex < lDerivedCarArray.GetLength(); ++liIndex)
            {
                CarData* lpCarData = lpProfile->FindCar(lDerivedCarArray[liIndex]);
                if (lpCarData != 0)
                {
                    lpCarData->SetUnlockSequenceAlreadyShown();
                }
            }

            --liNumWinsToAdd;
            if (liNumWinsToAdd == 0)
            {
                break;
            }
        }
    }

    // Every event junction with an offline event (id and mode), then, while the player is in a
    // traffic-light region, the offline and online event of the junction that light belongs to.
    void ProgressionDebugComponent::RenderRaceEvents(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        char laBuffer[KI_HUD_TEXT_LENGTH];
        CgsDev::StrStream lString(laBuffer, sizeof(laBuffer));
        lString << "Events:\n";

        const ProgressionData* lpProgressionData = mpProgressionManager->GetProgressionData();

        for (u32 luIndex = 0; luIndex < lpProgressionData->GetEventJunctionCount(); ++luIndex)
        {
            const RaceEventData* lpEventData = lpProgressionData->GetEventJunction(luIndex)->GetOfflineEvent();
            if (lpEventData != 0)
            {
                lString << "ID:  " << lpProgressionData->GetEventJunction(luIndex)->GetID() << "   "
                        << GetModeStringForEventData(static_cast<RaceEventData::EModeType>(lpEventData->GetMode())) << "\n";
            }
        }

        DrawTextWithOffsets(lpDisplay, &lString, 50.0f, 50.0f);
        lString.Reset();

        const BrnGameState::TriggerQueryManager* lpTriggerQueryManager = mpModeManager->GetTriggerQueryManager();
        const BrnTraffic::TrafficData* lpTrafficData = lpTriggerQueryManager->GetTrafficData();
        if (lpTriggerQueryManager != 0 && lpTriggerQueryManager->IsPlayerInTrafficLightRegion())
        {
            // DWARF cpp:1390 / :1391; one lpEventData (:1397) serves both events.
            const BrnTraffic::LightTriggerId lLightTriggerId = lpTriggerQueryManager->GetPlayerCurrentTrafficLightId();
            const BrnTraffic::JunctionLogicBox* lpJunctionLogicBox =
                lpTrafficData->GetJunctionLogicBoxForTrafficLight(lLightTriggerId);
            lString << "*** Junction Event Trigger ***\n\n";

            if (lpJunctionLogicBox != 0 && lpJunctionLogicBox->GetEventJunctionID() != static_cast<u32>(-1))
            {
                const RaceEventData* lpEventData = lpProgressionData->FindOfflineEvent(lpJunctionLogicBox->GetEventJunctionID());
                if (lpEventData != 0)
                {
                    RenderRaceEventData(lpDisplay, lpEventData, lString);
                }
                else
                {
                    lString << "\n### The offline event could not be found! ###\n";
                }

                lpEventData = lpProgressionData->FindOnlineEvent(lpJunctionLogicBox->GetEventJunctionID());
                if (lpEventData != 0)
                {
                    lString << "\n";
                    RenderRaceEventData(lpDisplay, lpEventData, lString);
                }
                else
                {
                    lString << "\n### The online event could not be found! ###\n";
                }
                lString << "\n";
            }
            else
            {
                lString << "No Event Data\n";
            }
        }

        DrawTextWithOffsets(lpDisplay, &lString, 250.0f, 200.0f);
    }

    // The event's mode and, for a race, its destination landmark, crash-breaker flag and rival
    // counts.
    void ProgressionDebugComponent::RenderRaceEventData(CgsDev::Debug2DImmediateRender* /*lpDisplay*/,
                                                        const RaceEventData* lpRaceEventData,
                                                        CgsDev::StrStream& lrStream)
    {
        const RaceEventData::EModeType leMode = static_cast<RaceEventData::EModeType>(lpRaceEventData->GetMode());
        lrStream << "Offline Event: ";
        lrStream << GetModeStringForEventData(leMode);
        lrStream << "\n";

        if (lpRaceEventData->GetMode() == RaceEventData::E_MODE_RACE)
        {
            const u32 luLandmarkId = lpRaceEventData->GetCheckpointData(0)->GetLandmarkId();
            lrStream << "Destination Landmark: LM_" << luLandmarkId << "\n";
            if (lpRaceEventData->GetFlag(RaceEventData::E_FLAG_CRASHBREAKER))
            {
                lrStream << "Crash Breaker: True\n";
            }
            else
            {
                lrStream << "Crash Breaker: False\n";
            }
            lrStream << "Start Rivals: " << static_cast<s32>(lpRaceEventData->GetStartRivalCount()) << "\n";
            lrStream << "Add Rivals: " << static_cast<s32>(lpRaceEventData->GetAddRivalCount()) << "\n";
        }
    }

    // Rank, medal totals and, when toggled, a 30-event window of the profile's events with their
    // medal letters: G / S / B for the rank-win, non-rank-win and special-win flags, f finished,
    // d discovered.
    void ProgressionDebugComponent::RenderProfileEvents(CgsDev::Debug2DImmediateRender* lpDisplay, const Profile* lpProfile)
    {
        char laBuffer[KI_HUD_TEXT_LENGTH];
        CgsDev::StrStream lString(laBuffer, sizeof(laBuffer));
        const u32 luEventCount = static_cast<u32>(lpProfile->miEventCount);
        lString << "-------------------------------------------------\n";

        if (mpProgressionManager->PlayerHasFinishedLastRank())
        {
            lString << "Rank progression complete\n\n";
        }
        else
        {
            const s8 li8Rank = mpProgressionManager->GetProgressionRank();
            const ProgressionData* lpProgressionData = mpProgressionManager->GetProgressionData();
            lString << "Current Rank: " << static_cast<s32>(li8Rank) << "/" << lpProgressionData->GetProgressionRankCount() << "\n";
            lString << "Next rank at " << lpProgressionData->GetProgressionRankData(li8Rank)->GetMedalThresholdToNextRank()
                    << " medals\n";
        }

        u32 luRankWin;
        u32 luNonRankWin;
        u32 luSpecialEventsWonBefore;
        const u32 luTotalWinsForCurrentRank = lpProfile->GetTotalWinCount(luRankWin, luNonRankWin, luSpecialEventsWonBefore);
        const u32 luTotalWinsFromTheStart = lpProfile->muMedalCountFromTheStart;
        lString << "Medals: G: " << luRankWin << " S: " << luNonRankWin << " B: " << luSpecialEventsWonBefore << " ( " << luTotalWinsForCurrentRank << " )\n";
        lString << "Medal Wins From The Start: " << luTotalWinsFromTheStart << "\n";
        lString << "\nEvents:\n-------------------------------------------------\n";

        if (mbShowProfileEventInfo)
        {
            u32 luEventStart;
            if (luEventCount > KI_NUM_EVENT_LINES)
            {
                luEventStart = static_cast<u32>(miEventStartIndex > 0 ? miEventStartIndex : 0);
                if (luEventStart > luEventCount - KI_NUM_EVENT_LINES)
                {
                    luEventStart = luEventCount - KI_NUM_EVENT_LINES;
                }
            }
            else
            {
                luEventStart = 0;
            }

            u32 luEventEnd = luEventStart + KI_NUM_EVENT_LINES;
            if (luEventEnd > luEventCount)
            {
                luEventEnd = luEventCount;
            }

            for (u32 luEvent = luEventStart; luEvent < luEventEnd; ++luEvent)
            {
                CGS_ASSERT_AT(luEvent < static_cast<u32>(lpProfile->miEventCount), "luIndex < static_cast<uint32_t>(miEventCount)", CGS_ARTIST_FILE_BRNPROFILE, 3004);
                const ProfileEvent* lpEvent = &lpProfile->maEvents[luEvent];
                CGS_ASSERT_AT(lpEvent, "lpEvent", CGS_ARTIST_FILE, 1615);

                char lpszMedal[] = ".....";   // copied as six bytes from the literal (ARTIST 0x823722F4..0x82372314)
                if (lpEvent->IsFlagSet(ProfileEvent::E_FLAG_RANK_WIN))
                {
                    lpszMedal[0] = 'G';
                }
                if (lpEvent->IsFlagSet(ProfileEvent::E_FLAG_NON_RANK_WIN))
                {
                    lpszMedal[1] = 'S';
                }
                if (lpEvent->IsFlagSet(ProfileEvent::E_FLAG_WON_SPECIAL_EVENT_BEFORE))
                {
                    lpszMedal[2] = 'B';
                }
                if (lpEvent->IsFlagSet(ProfileEvent::E_FLAG_FINISHED))
                {
                    lpszMedal[3] = 'f';
                }
                if (lpEvent->IsFlagSet(ProfileEvent::E_FLAG_DISCOVERED))
                {
                    lpszMedal[4] = 'd';
                }

                lString << "ID: " << lpEvent->GetID() << "  Medal: " << lpszMedal << "\n";
            }
        }

        DrawTextWithOffsets(lpDisplay, &lString, 250.0f, 30.0f);
    }

    // Every rival the profile has unlocked: id, car, unlock rank, state, district and the
    // takedowns needed to beat it.
    void ProgressionDebugComponent::RenderProfileRivals(CgsDev::Debug2DImmediateRender* lpDisplay, const Profile* lpProfile)
    {
        char laBuffer[KI_HUD_TEXT_LENGTH];
        CgsDev::StrStream lString(laBuffer, sizeof(laBuffer));
        lString << "Unlocked Rivals:\n----------------------------------\n";

        for (s32 liRivalIndex = 0; liRivalIndex < lpProfile->GetRivalCount(); ++liRivalIndex)
        {
            const RivalData* lpRivalData = lpProfile->GetRivalData(liRivalIndex);

            const Rival* lpRival = mpProgressionManager->mpProgressionData->FindRival(lpRivalData->mRivalId);
            const RivalData::EState leState = lpRivalData->meState;
            CGS_ASSERT_AT(lpRival, "lpRival", CGS_ARTIST_FILE, 1675);

            if (leState == RivalData::E_STATE_LOCKED)
            {
                continue;
            }

            const char* lpszState;
            switch (leState)
            {
            case RivalData::E_STATE_UNLOCKED: lpszState = "Unlocked"; break;
            case RivalData::E_STATE_FLEEING:  lpszState = "Fleeing";  break;
            case RivalData::E_STATE_BEATEN:   lpszState = "Beaten";   break;
            default:                          lpszState = "ERROR";    break;
            }

            char lacCarName[KI_CGSID_STRING_LEN];
            CgsIDUnCompress(lpRivalData->mCarId, lacCarName);

            // The rank and the target print sign-extended (ARTIST 0x82372704 extsb, 0x823727E4 extsh).
            lString << static_cast<u64>(lpRivalData->mRivalId) << "  " << lacCarName << "  R"
                    << static_cast<s32>(lpRival->GetUnlockRank()) << "  " << lpszState << "   -  "
                    << BrnWorld::WorldRegion::DistrictToString(lpRival->GetDistrict()) << " ("
                    << static_cast<s32>(lpRival->GetPursuitTarget()) << " TDs to win)\n";
        }

        DrawTextWithOffsets(lpDisplay, &lString, 550.0f, 30.0f);
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNPROFILE
