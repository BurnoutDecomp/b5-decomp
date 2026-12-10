#define CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS // ARTIST 0x823690C0 references 0x82007258.
#include "GameSource/GameState/Progression/BrnProgressionDebugComponent.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/Progression/BrnProgressionDebugComponent.cpp"
#include "GameSource/GameState/Progression/BrnProgressionManager.h"
#include "GameSource/GameState/Progression/BrnProfile.h"
#include "GameSource/GameState/Progression/BrnDerivedCars.h"                       // DerivedCarArray (AddSpecialEventWins)
#include "GameSource/GameState/Progression/BrnProgressionCarData.h"                // CarData
#include "GameSource/GameState/Progression/BrnProgressionRivalData.h"              // RivalData
#include "GameSource/GameState/ModeManager/BrnModeManager.h"                       // GetGameStateModule / mpTriggerQueryManager
#include "GameSource/GameState/BrnGameStateModule.h"                               // GetActivePlayerCarId / GetActivePlayerWheelId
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
#include <float.h>
#include <limits>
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

        // The profile event list shows at most this many events, from miEventStartIndex.
        const u32 KU_PROFILE_EVENTS_SHOWN = 30;

        // Every drive-thru in the world.
        const s32 KI_DRIVE_THRU_COUNT = 35;

        // The four rank bars are stacked this far apart.
        const f32 KF_RANK_BAR_SPACING = 50.0f;

        const ProgressionData* GetLoadedProgressionData(const CgsResource::ResourcePtr<ProgressionData>& lrData)
        {
            return lrData.HasMemoryResource() ? lrData.GetMemoryResource() : 0;
        }

        Vector2 MakeVector2(f32 lfX, f32 lfY)
        {
            return Vector2(lfX, lfY);
        }

        f32 FlushRankBarSubnormal(f32 lfValue)
        {
            if (lfValue != 0.0f && lfValue > -FLT_MIN && lfValue < FLT_MIN)
            {
                return lfValue < 0.0f ? -0.0f : 0.0f;
            }
            return lfValue;
        }

        f32 AddRankBarVectorLane(f32 lfA, f32 lfB)
        {
            // ARTIST vaddfp: flush subnormal inputs and the rounded result.
            return FlushRankBarSubnormal(FlushRankBarSubnormal(lfA) +
                                         FlushRankBarSubnormal(lfB));
        }

        s32 TruncateRankBarPercentage(f32 lfValue)
        {
            // ARTIST 8237EA2C fctiwz: truncate, saturate, and map NaN to INT_MIN.
            if (_isnan(lfValue) || lfValue <= -2147483648.0f)
                return (std::numeric_limits<s32>::min)();
            if (lfValue >= 2147483648.0f)
                return (std::numeric_limits<s32>::max)();
            return static_cast<s32>(lfValue);
        }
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
        CgsDev::RGBA lColour, Vector2 lv2Position, const char* lpcName)
    {
        const f32 lfRank = mpProgressionManager->GetProgressionRankForGameModeNormalised(leGameModeType);
        lpDisplay->DrawText(lpcName, lv2Position, 16.0f, rw::RGBA(255, 255, 255, 255), false);

        lv2Position.mV.y = AddRankBarVectorLane(lv2Position.mV.y, 15.0f);
        char lacText[KI_HUD_TEXT_LENGTH];
        CgsDev::StrStream lText(lacText, sizeof(lacText));
        lText << "\nDifficulty : " << TruncateRankBarPercentage(lfRank * 100.0f) << "%\n";
        lpDisplay->DrawText(lText.GetBuffer(), lv2Position, 16.0f, rw::RGBA(255, 255, 255, 255), false);

        lv2Position.mV.y = AddRankBarVectorLane(lv2Position.mV.y, 15.0f);
        const f32 lfMaxX = AddRankBarVectorLane(lv2Position.mV.x, 140.0f);
        const f32 lfMaxY = AddRankBarVectorLane(lv2Position.mV.y, 10.0f);
        // ARTIST vperm mask 82CDA350 selects {A.x, B.y, A.x, A.x}.
        Vector2 lv2Max;
        lv2Max.mV.x = lfMaxX;
        lv2Max.mV.y = lfMaxY;
        lv2Max.mV.z = lfMaxX;
        lv2Max.mV.w = lfMaxX;
        lpDisplay->DrawHorizontalBar(lv2Position, lv2Max, lfRank, 1.0f, lColour, rw::RGBA(0, 0, 0, 255));
    }

    // ARTIST 8235A1D0: append before checking the current character, retain the
    // breaking newline/space, and always publish the final line (including empty).
    void ProgressionDebugComponent::DrawTextWithOffsets(
        CgsDev::Debug2DImmediateRender* lpDisplay, CgsDev::StrStream* lpStream, f32 lfX, f32 lfY)
    {
        char lacLine[4096];
        CgsDev::StrStream lLine(lacLine, sizeof(lacLine));
        s32 liIndex = 0;
        s32 liLineLength = 0;
        s8 liChar = static_cast<s8>(lpStream->GetBuffer()[liIndex]);
        lLine.AppendFormat("%c", static_cast<s32>(liChar));

        while (liChar != 0)
        {
            if (liChar == '\n' || (liLineLength > 128 && liChar == ' '))
            {
                lpDisplay->DrawText(lLine.GetBuffer(), lfX, lfY, 12.0f, rw::RGBA(255, 255, 255, 255));
                lLine.Reset();
                lfY += 12.0f;
                liLineLength = 0;
            }
            ++liIndex;
            ++liLineLength;
            liChar = static_cast<s8>(lpStream->GetBuffer()[liIndex]);
            lLine.AppendFormat("%c", static_cast<s32>(liChar));
        }

        lpDisplay->DrawText(lLine.GetBuffer(), lfX, lfY, 12.0f, rw::RGBA(255, 255, 255, 255));
        lLine.Reset();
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
        s32 liWinsToAdd, RaceEventData::EModeType leModeType)
    {
        Profile* lpProfile = &mpProgressionManager->mProfile;
        CGS_ASSERT_AT(lpProfile, "lpProfile", CGS_ARTIST_FILE, 862);

        s32 liEventsAdded = 0;
        for (s32 liEventIndex = 0; liEventIndex < lpProfile->miEventCount; ++liEventIndex)
        {
            CGS_ASSERT_AT(static_cast<u32>(liEventIndex) <
                           static_cast<u32>(lpProfile->miEventCount),
                       "luIndex < static_cast<uint32_t>(miEventCount)", CGS_ARTIST_FILE_BRNPROFILE, 3004);
            ProfileEvent& lrEvent = lpProfile->maEvents[liEventIndex];
            const ProgressionData* lpProgressionData =
                GetLoadedProgressionData(mpProgressionManager->mpProgressionData);
            const RaceEventData* lpRaceEventData =
                lpProgressionData->FindOfflineEvent(lrEvent.GetID());
            CGS_ASSERT_AT(lpRaceEventData, "lpRaceEventData", CGS_ARTIST_FILE, 874);

            if (lpRaceEventData->GetMode() != static_cast<u8>(leModeType))
            {
                continue;
            }

            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "Adding event: " << liEventsAdded << "\n";
            }

            --liWinsToAdd;
            ++liEventsAdded;
            lrEvent.EnableFlags(static_cast<u16>(ProfileEvent::E_FLAG_DISCOVERED |
                                                 ProfileEvent::E_FLAG_RANK_WIN));
            if (liWinsToAdd == 0)
            {
                break;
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
        const ProgressionData* lpProgressionData =
            GetLoadedProgressionData(mpProgressionManager->mpProgressionData);
        const s32 liRivalCount = static_cast<s32>(lpProgressionData->GetRivalCount());
        for (s32 liRival = 0; liRival < liRivalCount; ++liRival)
        {
            mpProgressionManager->DefeatRivalAndUnlockCar(
                liRival, E_UNLOCK_SEQUENCE_TYPE_NONE);
        }
    }

    // X360 0x8239A240. FindAllDriveThrus deliberately sends all five final trophy checks even
    // when the trigger table contains no newly discovered drive-thrus.
    void ProgressionDebugComponent::FindAllDriveThrus()
    {
        const BrnTrigger::TriggerData* lpTriggerData =
            static_cast<const BrnTrigger::TriggerData*>(mpProgressionManager->mpTriggerData);
        Profile& lrProfile = mpProgressionManager->mProfile;

        for (s32 liRegionIndex = 0;
             liRegionIndex < lpTriggerData->GetGenericRegionCount();
             ++liRegionIndex)
        {
            const BrnTrigger::GenericRegion* lpRegion =
                lpTriggerData->GetGenericRegion(liRegionIndex);
            const BrnTrigger::GenericRegion::Type leType = lpRegion->GetType();
            if (!lpRegion->IsDriveThru())
            {
                continue;
            }

            const CgsID lRegionId = lpRegion->GetId();
            if (lrProfile.IsDriveThruDiscoverd(lRegionId, leType))
            {
                continue;
            }

            const s32 liTrophyType = lrProfile.AddDriveThru(lRegionId, leType);
            if (liTrophyType != TrophyUnlockData::E_UNLOCKTYPE_NONE)
            {
                mpProgressionManager->OnTrophyUnlock(liTrophyType);
                if (lrProfile.AreAllDriveThrusCompleted())
                {
                    mpProgressionManager->OnTrophyUnlock(
                        TrophyUnlockData::E_UNLOCKTYPE_FIND_ALL_DRIVE_THRUS);
                }
            }

            if (lrProfile.AreAllDriveThrusCompleted())
            {
                mpProgressionManager->mpAchievementManager->OnFindAllDriveThrus();
            }
            mpProgressionManager->mbDriveThrusDirty = true;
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
        const BrnResource::VehicleList* lpVehicleList = mpProgressionManager->mpVehicleList;
        for (s32 liVehicle = 0; liVehicle < lpVehicleList->GetVehicleCount(); ++liVehicle)
        {
            const BrnResource::VehicleListEntry* lpVehicleEntry =
                lpVehicleList->GetVehicleData(liVehicle);
            CGS_ASSERT_AT(lpVehicleEntry != 0, "lpVehicleListEntry != NULL", CGS_ARTIST_FILE, 375);

            const u8 lu8LiveryType = lpVehicleEntry->GetLiveryType();
            if (lu8LiveryType != BrnResource::VehicleListEntry::E_LIVERY_TYPE_COLOUR_ALT &&
                lu8LiveryType != BrnResource::VehicleListEntry::E_LIVERY_TYPE_SILVER)
            {
                continue;
            }

            CarData* lpCarData = mpProgressionManager->AddCar(
                lpVehicleEntry->GetId(), CarData::E_UNLOCK_TYPE_GOLD_SILVER);
            CGS_ASSERT_AT(lpCarData != 0, "lpCarData != NULL", CGS_ARTIST_FILE, 381);
            lpCarData->SetUnlockSequenceAlreadyShown();

            const CgsID lParentCarId = lpVehicleEntry->GetParentId();
            if (mpProgressionManager->mProfile.FindCar(lParentCarId) == 0)
            {
                CarData* lpParentCarData = mpProgressionManager->AddCar(
                    lParentCarId, CarData::E_UNLOCK_TYPE_GOLD_SILVER);
                CGS_ASSERT_AT(lpParentCarData != 0, "lpParentCarData != NULL", CGS_ARTIST_FILE, 387);
                lpParentCarData->SetUnlockSequenceAlreadyShown();
            }
        }
    }

    // X360 0x8237E690. Rank indexes start at one and stop before rank-1; each missing authored
    // free car is added as a gift and receives the console's 0.85 unlock deformation.
    void ProgressionDebugComponent::UnlockGiftCarsUpToRank(s32 liRank)
    {
        const s32 liLastRankExclusive = liRank - 1;
        if (liLastRankExclusive <= 1)
        {
            return;
        }

        for (s32 liRankIndex = 1; liRankIndex < liLastRankExclusive; ++liRankIndex)
        {
            const ProgressionData* lpProgressionData =
                GetLoadedProgressionData(mpProgressionManager->mpProgressionData);
            const ProgressionRankData* lpRankData =
                lpProgressionData->GetProgressionRankData(static_cast<u32>(liRankIndex));
            const CgsID lGiftCarId = lpRankData->GetFreeCarForRankUpID();

            if (mpProgressionManager->mProfile.FindCar(lGiftCarId) == 0)
            {
                CarData* lpCarData = mpProgressionManager->AddCar(
                    lGiftCarId, CarData::E_UNLOCK_TYPE_GIFT);
                lpCarData->SetUnlockDeformationAmount(0.85f);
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

            char lacText[KI_HUD_TEXT_LENGTH];
            CgsDev::StrStream lStream(lacText, sizeof(lacText));

            char lacSpawnCar[16];
            char lacSpawnWheels[16];
            char lacCurrentCar[16];
            char lacCurrentWheels[16];
            CgsIDUnCompress(lpProfile->GetSpawnCarId(), lacSpawnCar);
            CgsIDUnCompress(lpProfile->GetSpawnWheelId(), lacSpawnWheels);
            CgsIDUnCompress(mpModeManager->GetGameStateModule()->GetActivePlayerCarId(), lacCurrentCar);
            CgsIDUnCompress(mpModeManager->GetGameStateModule()->GetActivePlayerWheelId(), lacCurrentWheels);

            lStream << "Completion: ";
            lStream << mpProgressionManager->ComputeCompletionPercentage() << "%\n";
            lStream << "Car to spawn in on boot: ";
            lStream << lacSpawnCar;
            lStream << "\n";
            lStream << "Wheels to spawn in on boot: ";
            lStream << lacSpawnWheels;
            lStream << "\n";
            lStream << "Current Car: ";
            lStream << lacCurrentCar;
            lStream << "\n";
            lStream << "Current Wheels: ";
            lStream << lacCurrentWheels;
            lStream << "\n";

            if (mpProgressionManager->mi8ProgressionRank ==
                static_cast<s32>(mpProgressionManager->mpProgressionData->GetProgressionRankCount()))
            {
                lStream << "Final rank complete\n";
            }
            else
            {
                const s32 liRank = static_cast<s8>(mpProgressionManager->GetProgressionRank());
                lStream << "Current Rank: " << liRank << "\n";
            }

            lStream << "\n Race wins: ";
            lStream << lpProfile->GetNumWinsForGameMode(BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_RACE) << "\n";
            lStream << "Road Rage wins: ";
            lStream << lpProfile->GetNumWinsForGameMode(BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE) << "\n";
            lStream << "Stunt Attack wins: ";
            lStream << lpProfile->GetNumWinsForGameMode(BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK) << "\n";
            lStream << "Marked Man wins: ";
            lStream << lpProfile->GetNumWinsForGameMode(BrnGameState::GameStateModuleIO::E_MODE_MARKED_MAN) << "\n";
            lStream << "\n Event Rank Race wins: ";
            lStream << lpProfile->GetNumRankWinsForGameMode(BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_RACE) << "\n";
            lStream << "Event Rank Road Rage wins: ";
            lStream << lpProfile->GetNumRankWinsForGameMode(BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE) << "\n";
            lStream << "Event Rank Stunt Attack wins: ";
            lStream << lpProfile->GetNumRankWinsForGameMode(BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK) << "\n";
            lStream << "Event Rank Marked Man wins: ";
            lStream << lpProfile->GetNumRankWinsForGameMode(BrnGameState::GameStateModuleIO::E_MODE_MARKED_MAN) << "\n";

            lStream << "\n Race rank: ";
            const s32 liRaceRank = mpProgressionManager->GetProgressionRankForGameMode(
                BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_RACE);
            lStream << liRaceRank << "\n";
            lStream << "Road Rage rank: ";
            const s32 liRoadRageRank = mpProgressionManager->GetProgressionRankForGameMode(
                BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE);
            lStream << liRoadRageRank << "\n";
            const s32 liStuntRank = mpProgressionManager->GetProgressionRankForGameMode(
                BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK);
            lStream << "Stunt Attack rank: ";
            lStream << liStuntRank << "\n";
            const s32 liMarkedManRank = mpProgressionManager->GetProgressionRankForGameMode(
                BrnGameState::GameStateModuleIO::E_MODE_MARKED_MAN);
            lStream << "Marked Man rank: ";
            lStream << liMarkedManRank << "\n";

            BrnGameState::StreetManager* lpStreetManager = mpProgressionManager->mpStreetManager;
            lStream << "\nPar Show Time Road Rules: ";
            lStream << lpStreetManager->GetNumberOfParShowTimeRoadsRuledByLocalPlayer() << "\n";
            lStream << "Par Time Trail Road Rules: ";
            lStream << lpStreetManager->GetNumberOfParShowTimeRoadsRuledByLocalPlayer() << "\n";
            const s32 liRoadCount = lpStreetManager->GetStreetData()->GetRoadCount();
            lStream << "Road Count: ";
            lStream << liRoadCount << "\n";

            const BrnGameState::StuntManager* lpStuntManager = mpProgressionManager->mpStuntManager;
            lStream << "\nBillBoards done: ";
            lStream << lpProfile->GetStuntElementCount(BrnGameState::E_STUNT_ELEMENT_TYPE_BILLBOARD) << "\n";
            lStream << "BillBoards count: ";
            lStream << static_cast<s32>(lpStuntManager->GetTotalStuntElementCount(BrnGameState::E_STUNT_ELEMENT_TYPE_BILLBOARD)) << "\n";
            lStream << "Jumps done: ";
            lStream << lpProfile->GetStuntElementCount(BrnGameState::E_STUNT_ELEMENT_TYPE_JUMP) << "\n";
            lStream << "Jumps count: ";
            lStream << static_cast<s32>(lpStuntManager->GetTotalStuntElementCount(BrnGameState::E_STUNT_ELEMENT_TYPE_JUMP)) << "\n";
            lStream << "Smashes done: ";
            lStream << lpProfile->GetStuntElementCount(BrnGameState::E_STUNT_ELEMENT_TYPE_SMASH) << "\n";
            lStream << "Smashes count: ";
            lStream << static_cast<s32>(lpStuntManager->GetTotalStuntElementCount(BrnGameState::E_STUNT_ELEMENT_TYPE_SMASH)) << "\n";

            lStream << "\nTrue Number Of Rivals : ";
            lStream << mpProgressionManager->GetTrueNumberOfRivals() << "\n";
            lStream << "Number Of Beaten Rivals : ";
            lStream << mpProgressionManager->GetNumberOfBeatenRivals() << "\n";
            lStream << "\nDrive Thru Count : ";
            lStream << KI_DRIVE_THRU_COUNT << "\n";
            lStream << "Drive Thrus Found : ";
            lStream << lpProfile->GetDriveThrusFound() << "\n";

            s32 liDiscoveredEvents = 0;
            for (s32 liEvent = 0; liEvent < lpProfile->miEventCount; ++liEvent)
            {
                if (lpProfile->maEvents[liEvent].IsFlagSet(ProfileEvent::E_FLAG_DISCOVERED))
                {
                    ++liDiscoveredEvents;
                }
            }
            lStream << "\nDiscovered Events : ";
            lStream << liDiscoveredEvents << "\n";
            lStream << "Event Count : ";
            lStream << lpProfile->GetEventCount() << "\n";

            DrawTextWithOffsets(lpDisplay, &lStream, 60.0f, 40.0f);

            Vector2 lv2BarPosition = MakeVector2(1000.0f, 250.0f);
            DrawRankAsBar(lpDisplay, BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_RACE, rw::RGBA(0, 0, 255, 255), lv2BarPosition, "RACE");
            lv2BarPosition.mV.y += KF_RANK_BAR_SPACING;
            DrawRankAsBar(lpDisplay, BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE, rw::RGBA(255, 0, 0, 255), lv2BarPosition, "ROAD RAGE");
            lv2BarPosition.mV.y += KF_RANK_BAR_SPACING;
            DrawRankAsBar(lpDisplay, BrnGameState::GameStateModuleIO::E_MODE_MARKED_MAN, rw::RGBA(255, 255, 0, 255), lv2BarPosition, "MARKED MAN");
            lv2BarPosition.mV.y += KF_RANK_BAR_SPACING;
            DrawRankAsBar(lpDisplay, BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK, rw::RGBA(0, 255, 0, 255), lv2BarPosition, "STUNT RUN");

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
            char lacText[KI_HUD_TEXT_LENGTH];
            CgsDev::StrStream lStream(lacText, sizeof(lacText));
            lStream.Reset();
            lStream << "Rivals:\n";
            lpDisplay->DrawText(lStream.GetBuffer(), 32.0f, 46.0f, 12.0f, rw::RGBA(255, 255, 255, 255));

            for (s32 liRival = 0; liRival < mpProgressionManager->mpProgressionData->GetRivalCount(); ++liRival)
            {
                const Rival* lpRival = mpProgressionManager->mpProgressionData->GetRival(liRival);

                char lacCarId[16];
                CgsIDUnCompress(lpRival->GetCarId(), lacCarId);
                lStream << "   ";
                lStream << lpRival->GetName();
                lStream << ", CarID: ";
                lStream << lacCarId;
                lStream << ", District: ";
                lStream << BrnWorld::WorldRegion::DistrictToString(lpRival->GetDistrict());
                lStream << "\n";
            }

            DrawTextWithOffsets(lpDisplay, &lStream, 60.0f, 40.0f);
        }

        if (mbShowPlayerOpponents)
        {
            for (u32 luSet = 0; luSet < GetLoadedProgressionData(mpProgressionManager->mpProgressionData)->muCarOpponentsCount; ++luSet)
            {
                const CarOpponentSet& lrSet =
                    GetLoadedProgressionData(mpProgressionManager->mpProgressionData)->GetCarOpponentSets()[luSet];

                CgsDev::SimpleStrStream lStream;
                char lacCarId[16];
                CgsIDUnCompress(lrSet.GetPlayerCarId(), lacCarId);
                lStream << lacCarId;
                lStream << " (";
                for (s32 liOpponent = 0; liOpponent < lrSet.GetOpponentCount(); ++liOpponent)
                {
                    CGS_ASSERT_AT(liOpponent >= 0 && liOpponent < lrSet.GetOpponentCount(),
                               "liCarOpponentIndex >= 0 && liCarOpponentIndex < miOpponentCount", "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\progression\\BrnOpponentData.h", 224);
                    CgsIDUnCompress(lrSet.GetCarOpponent(liOpponent)->GetCarId(), lacCarId);
                    lStream << lacCarId;
                    lStream << " ";
                }
                lStream << ")";

                lpDisplay->DrawText(lStream.GetBuffer(), 100.0f,
                              static_cast<f32>(luSet) * 20.0f + 100.0f, 16.0f, rw::RGBA(255, 255, 255, 255));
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

        s32 liWinsToAdd = miNumberOfSpecialEventWinsToAdd;
        s32 liWinsAdded = 0;

        for (u32 luEvent = 0; luEvent < static_cast<u32>(lpProfile->miEventCount); ++luEvent)
        {
            CGS_ASSERT_AT(luEvent < static_cast<u32>(lpProfile->miEventCount), "luIndex < static_cast<uint32_t>(miEventCount)", CGS_ARTIST_FILE_BRNPROFILE, 3004);
            ProfileEvent& lrEvent = lpProfile->maEvents[luEvent];

            const ProgressionData* lpProgressionData = GetLoadedProgressionData(mpProgressionManager->mpProgressionData);
            const RaceEventData* lpRaceEventData = lpProgressionData->FindOfflineEvent(lrEvent.GetID());
            CGS_ASSERT_AT(lpRaceEventData, "lpRaceEventData", CGS_ARTIST_FILE, 874);

            if (lpRaceEventData->GetSpecialEventCarId() == 0)
            {
                continue;
            }

            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "Adding event: " << liWinsAdded << "\n";
            }

            const CgsID lPlayerCarCgsID = lpRaceEventData->GetSpecialEventCarId();
            ++liWinsAdded;
            CGS_ASSERT_AT(lPlayerCarCgsID != 0, "lPlayerCarCgsID != kCGSID_NULL", CGS_ARTIST_FILE, 940);

            DerivedCarArray lDerivedCars;
            lDerivedCars.ConstructPatternLiveryList(mpProgressionManager->mpVehicleList, lPlayerCarCgsID);
            mpProgressionManager->UnlockDerivedCarCollection(lDerivedCars);

            lrEvent.SetFlags(static_cast<u16>(lrEvent.GetFlags() | ProfileEvent::E_FLAG_DISCOVERED |
                                              ProfileEvent::E_FLAG_RANK_WIN | ProfileEvent::E_FLAG_WON_SPECIAL_EVENT_BEFORE));

            for (u32 luCar = 0; luCar < lDerivedCars.GetLength(); ++luCar)
            {
                const CgsID lCarId = lDerivedCars.GetItem(luCar);
                for (s32 liProfileCar = 0; liProfileCar < lpProfile->miCarCount; ++liProfileCar)
                {
                    if (lpProfile->maCars[liProfileCar].GetId() == lCarId)
                    {
                        CarData* lpCar = &lpProfile->maCars[liProfileCar];
                        if (lpCar != 0)
                        {
                            lpCar->SetUnlockSequenceAlreadyShown();
                        }
                        break;
                    }
                }
            }

            --liWinsToAdd;
            if (liWinsToAdd == 0)
            {
                break;
            }
        }
    }

    // Every event junction with an offline event (id and mode), then, while the player is in a
    // traffic-light region, the offline and online event of the junction that light belongs to.
    void ProgressionDebugComponent::RenderRaceEvents(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        char lacText[KI_HUD_TEXT_LENGTH];
        CgsDev::StrStream lStream(lacText, sizeof(lacText));
        lStream << "Events:\n";

        const ProgressionData* lpProgressionData = GetLoadedProgressionData(mpProgressionManager->mpProgressionData);
        CgsDev::StrStreamBase& lrStream = lStream;

        for (u32 luJunction = 0; luJunction < lpProgressionData->muEventJunctionCount; ++luJunction)
        {
            const RaceEventData* lpOfflineEvent = lpProgressionData->GetEventJunctions()[luJunction].GetOfflineEvent();
            if (lpOfflineEvent == 0)
            {
                continue;
            }

            const char* lpcMode = GetModeStringForEventData(static_cast<RaceEventData::EModeType>(lpOfflineEvent->GetMode()));
            const u32 luJunctionId = lpProgressionData->GetEventJunction(luJunction)->GetID();
            lStream << "ID:  ";
            lrStream << luJunctionId;
            lStream << "   ";
            lStream << lpcMode;
            lStream << "\n";
        }

        DrawTextWithOffsets(lpDisplay, &lStream, 50.0f, 50.0f);
        lStream.Reset();

        const BrnGameState::TriggerQueryManager* lpTriggerQueryManager = mpModeManager->GetTriggerQueryManager();
        const BrnTraffic::TrafficData* lpTrafficData = lpTriggerQueryManager->GetTrafficData();
        if (lpTriggerQueryManager != 0 && lpTriggerQueryManager->IsPlayerInTrafficLightRegion())
        {
            const BrnTraffic::JunctionLogicBox* lpJunction =
                lpTrafficData->GetJunctionLogicBoxForTrafficLight(lpTriggerQueryManager->GetPlayerCurrentTrafficLightId());
            lStream << "*** Junction Event Trigger ***\n\n";

            const char* lpcTail;
            if (lpJunction == 0 || lpJunction->GetEventJunctionID() == static_cast<u32>(-1))
            {
                lpcTail = "No Event Data\n";
            }
            else
            {
                const RaceEventData* lpOfflineEvent = 0;
                for (u32 luJunction = 0; luJunction < lpProgressionData->muEventJunctionCount; ++luJunction)
                {
                    if (lpProgressionData->GetEventJunctions()[luJunction].GetID() == lpJunction->GetEventJunctionID())
                    {
                        lpOfflineEvent = lpProgressionData->GetEventJunctions()[luJunction].GetOfflineEvent();
                        break;
                    }
                }
                if (lpOfflineEvent != 0)
                {
                    RenderRaceEventData(lpDisplay, lpOfflineEvent, lStream);
                }
                else
                {
                    lStream << "\n### The offline event could not be found! ###\n";
                }

                const RaceEventData* lpOnlineEvent = 0;
                for (u32 luJunction = 0; luJunction < lpProgressionData->muEventJunctionCount; ++luJunction)
                {
                    if (lpProgressionData->GetEventJunctions()[luJunction].GetID() == lpJunction->GetEventJunctionID())
                    {
                        lpOnlineEvent = lpProgressionData->GetEventJunctions()[luJunction].GetOnlineEvent();
                        break;
                    }
                }
                if (lpOnlineEvent != 0)
                {
                    lStream << "\n";
                    RenderRaceEventData(lpDisplay, lpOnlineEvent, lStream);
                }
                else
                {
                    lStream << "\n### The online event could not be found! ###\n";
                }
                lpcTail = "\n";
            }

            lStream << lpcTail;
        }

        DrawTextWithOffsets(lpDisplay, &lStream, 250.0f, 200.0f);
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
        char lacText[KI_HUD_TEXT_LENGTH];
        CgsDev::StrStream lStream(lacText, sizeof(lacText));
        const u32 luEventCount = static_cast<u32>(lpProfile->miEventCount);
        lStream << "-------------------------------------------------\n";

        if (mpProgressionManager->mi8ProgressionRank ==
            static_cast<s32>(mpProgressionManager->mpProgressionData->GetProgressionRankCount()))
        {
            lStream << "Rank progression complete\n\n";
        }
        else
        {
            const s32 liRank = static_cast<s8>(mpProgressionManager->GetProgressionRank());
            const ProgressionData* lpProgressionData = GetLoadedProgressionData(mpProgressionManager->mpProgressionData);
            const u32 luRankCount = lpProgressionData->GetProgressionRankCount();
            lStream << "Current Rank: ";
            lStream << liRank << "/" << luRankCount << "\n";
            const s32 liNextRankMedals =
                lpProgressionData->GetProgressionRankData(static_cast<u32>(liRank))->GetMedalThresholdToNextRank();
            lStream << "Next rank at ";
            lStream << liNextRankMedals << " medals\n";
        }

        u32 luGoldWins;
        u32 luSilverWins;
        u32 luBronzeWins;
        const u32 luTotalWins = lpProfile->GetTotalWinCount(luGoldWins, luSilverWins, luBronzeWins);
        const u32 luMedalsFromTheStart = lpProfile->muMedalCountFromTheStart;
        lStream << "Medals: G: ";
        lStream << luGoldWins << " S: " << luSilverWins << " B: " << luBronzeWins << " ( " << luTotalWins << " )\n";
        lStream << "Medal Wins From The Start: ";
        lStream << luMedalsFromTheStart << "\n";
        lStream << "\nEvents:\n-------------------------------------------------\n";

        if (mbShowProfileEventInfo)
        {
            u32 luFirst;
            if (luEventCount <= KU_PROFILE_EVENTS_SHOWN)
            {
                luFirst = 0;
            }
            else
            {
                s32 liFirst = miEventStartIndex;
                if (!(liFirst > 0))
                {
                    liFirst = 0;
                }
                luFirst = static_cast<u32>(liFirst);
                if (luFirst > luEventCount - KU_PROFILE_EVENTS_SHOWN)
                {
                    luFirst = luEventCount - KU_PROFILE_EVENTS_SHOWN;
                }
            }

            u32 luEnd = luFirst + KU_PROFILE_EVENTS_SHOWN;
            if (luEnd > luEventCount)
            {
                luEnd = luEventCount;
            }

            CgsDev::StrStreamBase& lrStream = lStream;
            for (u32 luEvent = luFirst; luEvent < luEnd; ++luEvent)
            {
                CGS_ASSERT_AT(luEvent < static_cast<u32>(lpProfile->miEventCount), "luIndex < static_cast<uint32_t>(miEventCount)", CGS_ARTIST_FILE_BRNPROFILE, 3004);
                const ProfileEvent* lpEvent = &lpProfile->maEvents[luEvent];
                CGS_ASSERT_AT(lpEvent, "lpEvent", CGS_ARTIST_FILE, 1615);

                char lacMedal[6] = { '.', '.', '.', '.', '.', '\0' };
                if (lpEvent->IsFlagSet(ProfileEvent::E_FLAG_RANK_WIN))
                {
                    lacMedal[0] = 'G';
                }
                if (lpEvent->IsFlagSet(ProfileEvent::E_FLAG_NON_RANK_WIN))
                {
                    lacMedal[1] = 'S';
                }
                if (lpEvent->IsFlagSet(ProfileEvent::E_FLAG_WON_SPECIAL_EVENT_BEFORE))
                {
                    lacMedal[2] = 'B';
                }
                if (lpEvent->IsFlagSet(ProfileEvent::E_FLAG_FINISHED))
                {
                    lacMedal[3] = 'f';
                }
                if (lpEvent->IsFlagSet(ProfileEvent::E_FLAG_DISCOVERED))
                {
                    lacMedal[4] = 'd';
                }

                lStream << "ID: ";
                lrStream << lpEvent->GetID();
                lStream << "  Medal: ";
                lStream << lacMedal;
                lStream << "\n";
            }
        }

        DrawTextWithOffsets(lpDisplay, &lStream, 250.0f, 30.0f);
    }

    // Every rival the profile has unlocked: id, car, unlock rank, state, district and the
    // takedowns needed to beat it.
    void ProgressionDebugComponent::RenderProfileRivals(CgsDev::Debug2DImmediateRender* lpDisplay, const Profile* lpProfile)
    {
        char lacText[KI_HUD_TEXT_LENGTH];
        CgsDev::StrStream lStream(lacText, sizeof(lacText));
        CgsDev::StrStreamBase& lrStream = lStream;
        lStream << "Unlocked Rivals:\n----------------------------------\n";

        for (s32 liRival = 0; liRival < lpProfile->GetRivalCount(); ++liRival)
        {
            const RivalData* lpRivalData =
                (liRival >= 0 && liRival < lpProfile->GetRivalCount()) ? lpProfile->GetRivalData(liRival) : 0;

            const Rival* lpRival = mpProgressionManager->mpProgressionData->FindRival(lpRivalData->mRivalId);
            const RivalData::EState leState = lpRivalData->meState;
            CGS_ASSERT_AT(lpRival, "lpRival", CGS_ARTIST_FILE, 1675);

            if (leState == RivalData::E_STATE_LOCKED)
            {
                continue;
            }

            const char* lpcState;
            switch (leState)
            {
            case RivalData::E_STATE_UNLOCKED: lpcState = "Unlocked"; break;
            case RivalData::E_STATE_FLEEING:  lpcState = "Fleeing";  break;
            case RivalData::E_STATE_BEATEN:   lpcState = "Beaten";   break;
            default:                          lpcState = "ERROR";    break;
            }

            char lacCarId[16];
            CgsIDUnCompress(lpRivalData->mCarId, lacCarId);

            lrStream << static_cast<u64>(lpRivalData->mRivalId);
            lStream << "  ";
            lStream << lacCarId;
            lStream << "  R";
            lrStream << static_cast<s32>(static_cast<u8>(lpRival->GetUnlockRank()));
            lStream << "  ";
            lStream << lpcState;
            lStream << "   -  ";
            lStream << BrnWorld::WorldRegion::DistrictToString(lpRival->GetDistrict());
            lStream << " (";
            lrStream << static_cast<s32>(static_cast<u16>(lpRival->GetPursuitTarget()));
            lStream << " TDs to win)\n";
        }

        DrawTextWithOffsets(lpDisplay, &lStream, 550.0f, 30.0f);
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNPROFILE
