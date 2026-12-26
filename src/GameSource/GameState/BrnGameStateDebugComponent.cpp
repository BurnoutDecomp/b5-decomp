#include "GameSource/GameState/BrnGameStateDebugComponent.h"

#include "GameSource/GameState/BrnGameStateModule.h"
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"
#include "GameSource/GameState/Progression/BrnProgressionManager.h"
#include "GameSource/GameState/Offences/BrnStuntManager.h"
#include "GameSource/GameState/StreetData/BrnGameStateStreetManager.h"
#include "GameSource/GameState/TrainingManager/BrnTrainingManager.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsTypes.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"
#include "SharedClasses/World/BrnWorldRegion.h"
#include "SharedClasses/Trigger/BrnLandmark.h"
#include "SharedClasses/Trigger/BrnRegion.h"
#include "SharedClasses/Trigger/BrnTriggerBase.h"
#include "SharedClasses/Trigger/BrnTriggerData.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/vector3_operation_inline.h"   // Magnitude, AngleBetweenVectors, Dot
#include "SDKs/EATech/include/rw/math/vpu/detail/scalar_operation_platform_inline.h"   // Sgn
#include "rw/math/vpu/vector2_operation.h"  // operator*, operator-
#include "rw/math/fpu/scalar_operation.h"   // Sin, Cos

#include <cmath>
#include <xtl.h>
namespace BrnGameState
{
namespace
{
    // DWARF BrnGameStateDebugComponent.cpp:31 / :32 (:30 KAC_START_ROAD_RAGE_MESSAGE has no reader and no image bytes).
    const char KAC_TIME_UP_MESSAGE[35] = "Come in number 5, your time is up!";   // 0x82029F34
    const rw::RGBA K_START_ROAD_RAGE_MESSAGE_COLOUR(255, 0, 0, 255);             // 0x82CDBA30 (0xFF0000FF)

    // X360 data recovered from the exact bytes at 0x8202A1A0. The matcher reads the first 66
    // words in this order; the final all-ones word at +0x210 is present in the image but is not
    // examined. The lookup fallback is row 66 of the independent name table below.
    const CgsID KA_ROAD_IDS[67] =
    {
        0x0000000000060F4EULL, 0x0000000000060442ULL, 0x000000000006028CULL, 0x000000000005E3EBULL,
        0x00000000000609BAULL, 0x000000000005FF66ULL, 0x0000000000060B65ULL, 0x00000000000604EAULL,
        0x000000000005E4A7ULL, 0x00000000000606D5ULL, 0x000000000005FDF0ULL, 0x000000000005FFCEULL,
        0x0000000000061061ULL, 0x0000000000060BC4ULL, 0x000000000005E344ULL, 0x000000000005FD54ULL,
        0x000000000005FC83ULL, 0x0000000000060DA2ULL, 0x0000000000060A8DULL, 0x000000000005FF25ULL,
        0x000000000005FCB5ULL, 0x0000000000060284ULL, 0x0000000000060EBCULL, 0x0000000000060B9CULL,
        0x0000000000060F6DULL, 0x00000000000608E2ULL, 0x000000000005E851ULL, 0x000000000006021CULL,
        0x000000000005FDECULL, 0x0000000000060665ULL, 0x0000000000060421ULL, 0x0000000000060B52ULL,
        0x0000000000060AB0ULL, 0x0000000000060CA8ULL, 0x0000000000060220ULL, 0x000000000005FD44ULL,
        0x0000000000060F91ULL, 0x0000000000060DC6ULL, 0x000000000005F643ULL, 0x000000000006108FULL,
        0x0000000000060867ULL, 0x000000000005E2C7ULL, 0x0000000000060CACULL, 0x000000000005DA6BULL,
        0x0000000000060DAEULL, 0x00000000000608A1ULL, 0x000000000005E87EULL, 0x000000000005E2C9ULL,
        0x0000000000061121ULL, 0x000000000005DCA5ULL, 0x0000000000060988ULL, 0x000000000005E6AEULL,
        0x0000000000061186ULL, 0x0000000000060222ULL, 0x00000000000607BDULL, 0x000000000005EAA3ULL,
        0x0000000000060950ULL, 0x000000000005FD8DULL, 0x00000000000602B7ULL, 0x00000000000604F7ULL,
        0x00000000000609D0ULL, 0x0000000000061024ULL, 0x000000000005FFEEULL, 0x00000000000602ACULL,
        0x000000000005FFA0ULL, 0x000000000005E806ULL, 0xFFFFFFFFFFFFFFFFULL
    };

    // X360 char[67][30] at 0x8202A3B8. SHA256 of the recovered 2010 bytes:
    // 592c8050b62dc87035a95632925ed619fa80dbd146a6eaf30647c43c50f1b3fa
    const char KAC_ROAD_NAMES[67][30] =
    {
        "S. BAY EXPRESSWAY",
        "N. MOUNTAIN DRIVE",
        "CROSS PASS",
        "DOYLE ST",
        "8TH STREET",
        "YOUNG AVE",
        "SULLIVAN AVE",
        "RACK WAY",
        "3RD ST",
        "HANS WAY",
        "SHEPHERD AVE",
        "FRANKE AVE",
        "HEALY AVENUE S.",
        "W. CRAWFORD DRIVE",
        "4TH ST",
        "FRY AVE",
        "5TH ST",
        "ROBERTS PKWY",
        "7TH STREET S.",
        "WARREN AVE",
        "6TH ST",
        "NELSON WAY",
        "WEBSTER AVE",
        "HAWLEY AVE",
        "I-88 SECTION 3",
        "S. ROUSE DRIVE",
        "GLANCEY AVE",
        "READ LANE",
        "GABRIEL AVE",
        "S. MOUNTAIN DRIVE",
        "PINE ROAD",
        "NAKAMURA AVE",
        "9TH STREET",
        "MOORE AVE",
        "BAERPASS",
        "EVANS BLVD",
        "I-88 SECTION 4",
        "HEALY AVE N.",
        "1ST ST",
        "I-88 SECTION 1",
        "N. LAKE DRIVE",
        "SPLIT POINT",
        "HUDSON AVE",
        "ANGUS WHARF",
        "PARR AVE",
        "S. LAKE DRIVE",
        "RIVERSIDE AVE",
        "WATT ST",
        "E. CRAWFORD DRIVE",
        "SCHELL WAY",
        "HALL AVE",
        "2ND ST",
        "I-88 SECTION 2",
        "N. ROUSE DRIVE",
        "LUCAS WAY",
        "ROOT AVE",
        "NEWTON DRIVE",
        "PARADISE AVE",
        "CHUBB LANE",
        "SCHEMBRI PASS",
        "7TH STREET N.",
        "HARBER STREET",
        "HAMILTON AVE",
        "UPHILL DRIVE",
        "KING AVE",
        "PATTERSON AVE",
        "_"
    };

    // X360 char[5][20] at 0x8202AB98. This fixed local array is not the separately declared
    // KAPC_COUNTY_NAMES_ALT pointer table. SHA256 of the recovered 100 bytes:
    // f8de432db027bfcf1d12659fbc0450518646aa847bb38ddff9f8da6cbd2d6d6b
    const char KAC_COUNTY_NAMES[5][20] =
    {
        "PALM BAY",
        "SILVER LAKE",
        "HARBOUR TOWN",
        "WHITE MOUNTAIN",
        "DOWNTOWN"
    };
}
    // X360 0x823574A0. The console calls the folded base-component reset, then asserts/stores the
    // owner, clears bytes +0x10..+0x16, and clears the 32-bit training-message selector at +0x18.
    // Byte +0x17 and the text buffer are intentionally left untouched, as in ARTIST.
    void GameStateDebugComponent::Construct(GameStateModule* lpGameStateModule)
    {
        DebugComponent::Construct();   // ARTIST 0x823574BC (folded at 0x8284CB38)

        CGS_ASSERT_AT(lpGameStateModule != 0, "lpGameStateModule != NULL", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/BrnGameStateDebugComponent.cpp", 205);

        mpGameStateModule = lpGameStateModule;
        mbShowUpComingRoadRules = false;
        mbDebugThisLandmark = false;
        mbDebugNextLandmark = false;
        mbDebugRenderFinishLines = false;
        mbDebugCheckpointTimes = false;
        mbDrawStuntBreakdown = false;
        mbDrawMiscInfo = false;
        meTrainingMessage = 0;
    }

    // ARTIST 0x82375464..0x82375468, inlined in GameStateModule::Destruct.
    void GameStateDebugComponent::Destruct()
    {
        mpGameStateModule = 0;
        DebugComponent::Destruct();   // folded at 0x8284CB38
    }

    const char* GameStateDebugComponent::GetName() const
    {
        return "Game State"; // X360 0x82357528
    }

    // X360 OnActivate 0x82376AA8. The Hex-Rays int return is the last registration helper's r3;
    // the vtable declaration is void, and the assembly takes only this. Keep all 25 original
    // registrations, their storage owners and their ordering, including rows with no confirmed
    // original consumer below the current image-wide reader evidence.
    void GameStateDebugComponent::OnActivate()
    {
        RegisterVariable(&mbShowUpComingRoadRules, "Show upcoming roads");
        RegisterVariable(&mpGameStateModule->GetCarSelectManager()->mbDEBUG_DisableUnlock,
                         "Disable car unlock movies");
        RegisterVariable(&mpGameStateModule->GetCarSelectManager()->mbDEBUG_UnlockTrophyCarsForTesting,
                         "Unlock trophy cars on each Junkyard visit");
        RegisterVariable(&mpGameStateModule->GetCarSelectManager()->mbDEBUG_UnlockShutdownCarsForTesting,
                         "Unlock shutdown cars on each Junkyard visit");
        RegisterVariable(&mpGameStateModule->GetStuntManager()->mbAlwaysToJumpCameras,
                         "Always do jump cameras");
        RegisterVariable(&mbDrawStuntBreakdown, "Show stunt breakdown");
        RegisterVariable(&mbDebugRenderFinishLines, "Draw finish lines");
        RegisterVariable(&mbDebugNextLandmark, "Draw arrow to next landmark");
        RegisterVariable(&mbDebugThisLandmark, "Debug current landmark");
        RegisterVariable(&mpGameStateModule->mbAllowSnapRaceMode, "Snap race enabled");
        RegisterVariable(&mpGameStateModule->mbDebugLimitSnapRaceStartConditions,
                         "Limit snap race start conditions");
        RegisterVariable(&mpGameStateModule->mbDebugMakeAllTakedownsSignature,
                         "Make all TDs signature");
        RegisterVariable(&mpGameStateModule->muDebugSigTDRegionIndex, "Sig TD region index");
        RegisterVariable(&mpGameStateModule->mbDrawCrashDebugText, "Show crashing debug");
        RegisterVariable(&mpGameStateModule->mbDrawSignatureTakedownRegionText,
                         "Show signature TD region");
        RegisterVariable(&mbDebugCheckpointTimes, "Debug checkpoint times");
        RegisterVariable(&mbDrawMiscInfo, "Show misc info");
        RegisterFunction(&GameStateDebugComponent::ClearTrainingFlagsCallback, this,
                         "Reset training states");
        RegisterFunction(&GameStateDebugComponent::ToggleShowtimeCallback, this,
                         "Toggle Showtime control");

        // (no local: ARTIST re-reads mpGameStateModule for each registration, 0x82376C98..0x82376CEC)
        RegisterVariable(&mpGameStateModule->GetStreetManager()->miCurrentPlayerRoadIndex, "Current road index");
        RegisterVariable(&mpGameStateModule->GetStreetManager()->miNewestLeftPlayerRoadIndex, "LEFT road index");
        RegisterVariable(&mpGameStateModule->GetStreetManager()->miNewestForwardPlayerRoadIndex, "FORWARD road index");
        RegisterVariable(&mpGameStateModule->GetStreetManager()->miNewestRightPlayerRoadIndex, "RIGHT road index");
        RegisterVariable(&meTrainingMessage, "Training Message");
        SetRange(&meTrainingMessage, 0, 76);
        RegisterFunction(&GameStateDebugComponent::PlayTrainingMessageCallback, this, "Play Message");
    }

    // X360 0x8236CAB8 tail-calls the owning TrainingManager's debug clear function.
    void GameStateDebugComponent::ClearTrainingFlagsCallback(void* lpData)
    {
        GameStateDebugComponent* lpThis = static_cast<GameStateDebugComponent*>(lpData);
        lpThis->mpGameStateModule->GetTrainingManager()->DEBUG_ClearTrainingFlags();
    }

    // X360 0x823578F8 stores true in GameStateModule::mbToggleShowtimeBehaviour.
    void GameStateDebugComponent::ToggleShowtimeCallback(void* lpData)
    {
        GameStateDebugComponent* lpThis = static_cast<GameStateDebugComponent*>(lpData);
        lpThis->mpGameStateModule->ToggleShowtimeBehaviour();
    }

    // X360 0x82357910 stores the selected type first, then latches the training state to pending.
    void GameStateDebugComponent::PlayTrainingMessageCallback(void* lpData)
    {
        // DWARF BrnGameStateDebugComponent.cpp:707 lpDebugComponent. DWARF's GameStateModule declares no
        // GetTrainingManager: ARTIST re-reads mpGameStateModule for each store into the embedded mTrainingManager
        // (0x82357930 lwz r11, 0xc(r3) again; stwx +0xB634, +0xB630).
        GameStateDebugComponent* lpDebugComponent = static_cast<GameStateDebugComponent*>(lpData);
        lpDebugComponent->mpGameStateModule->mTrainingManager.meCurrentTrainingType =
            static_cast<BrnProgression::ETrainingType>(lpDebugComponent->meTrainingMessage);
        lpDebugComponent->mpGameStateModule->mTrainingManager.meTrainingState = E_TRAINING_STATE_PENDING_MESSAGE;
    }
    // X360 0x82357860 compares a full CgsID (PPC ld/cmpld) against the first 66 table words;
    // the 67th word is not a candidate. A miss selects the final display label at row 66.
    s32 GameStateDebugComponent::FindRoadNameIndexFromId(CgsID lRoadId)
    {
        s32 liRoadIndex;   // DWARF BrnGameStateDebugComponent.cpp:677
        for (liRoadIndex = 0; liRoadIndex < 66; ++liRoadIndex)
        {
            if (lRoadId == KA_ROAD_IDS[liRoadIndex])
            {
                break;
            }
        }

        return liRoadIndex;
    }

    // X360 0x8236C950. It draws the StreetManager's left and right road branches; invalid road
    // indices use CgsID zero, which resolves through FindRoadNameIndexFromId to the '_' row.
    void GameStateDebugComponent::DrawUpcomingRoads(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        // DWARF :570..:578. ARTIST guards the colour's one-time construction with a flag word (0x8236C974..0x8236C990,
        // 0xFF14B414 stored to 0x82FAE270) and passes 370.0f (0x820298E0) / 870.0f (0x8202E80C) as x, 70.0f (0x820051BC)
        // as y and 30.0f (0x82029F30) as the size.
        static const rw::RGBA KU_INFO_TEXT_COLOUR(20, 180, 20, 255);
        // DWARF says only const; static follows the colour above. ARTIST loads the unity's shared 30.0f literal
        // (0x82029F30) at 0x8236CA0C / 0x8236CA80.
        static const f32 KF_TEXT_SIZE = 30.0f;
        f32 lfTextXPos = 370.0f;
        f32 lfTextYPos = 70.0f;      // 70.0f @0x820051BC (ARTIST 0x8236C9C4)
        Vector2 lTextPos;
        int32_t liRoadNameIndex;

        // StreetManager::GetLeftPlayerRoadId / GetRightPlayerRoadId are header-inline (BrnGameStateStreetManager.h:462 / :465),
        // inlined here at 0x8236C9D0..0x8236C9F4 / 0x8236CA50..0x8236CA78; the module's StreetManager is re-read per block
        // (`lwz r9,0xC(r28)` at 0x8236C998 / 0x8236CA34).
        lTextPos.Set(lfTextXPos, lfTextYPos);
        liRoadNameIndex = FindRoadNameIndexFromId(mpGameStateModule->GetStreetManager()->GetLeftPlayerRoadId());
        lpDisplay->DrawText(KAC_ROAD_NAMES[liRoadNameIndex], lTextPos, KF_TEXT_SIZE, KU_INFO_TEXT_COLOUR, false);

        lfTextXPos = 870.0f;   // 870.0f @0x8202E80C (ARTIST 0x8236CA40)
        lTextPos.Set(lfTextXPos, lfTextYPos);
        liRoadNameIndex = FindRoadNameIndexFromId(mpGameStateModule->GetStreetManager()->GetRightPlayerRoadId());
        lpDisplay->DrawText(KAC_ROAD_NAMES[liRoadNameIndex], lTextPos, KF_TEXT_SIZE, KU_INFO_TEXT_COLOUR, false);
    }

    // X360 0x82357538. The profile's per-county counts are completed elements; the StuntManager
    // table supplies the total for each of the three original element categories.
    void GameStateDebugComponent::DrawStuntBreakdown(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        const f32 KF_DEFAULT_X       = 80.0f;   // 0x82004A18
        const f32 KF_DEFAULT_Y       = 50.0f;   // 0x820138DC
        const f32 KF_SPACING_Y_SMALL = 20.0f;   // 0x820054CC
        const f32 KF_SPACING_Y_LARGE = 40.0f;   // 0x82004D0C

        f32 lfTextX = KF_DEFAULT_X;
        f32 lfTextY = KF_DEFAULT_Y;

        for (s32 liCountyIndex = 0; liCountyIndex < BrnWorld::E_COUNTY_VALID_COUNT; ++liCountyIndex)
        {
            char    lacBuff[90];
            Vector2 lTextPos;

            lTextPos.Set(lfTextX, lfTextY);
            lpDisplay->DrawText(KAC_COUNTY_NAMES[liCountyIndex], lTextPos, 16.0f, rw::RGBA(255, 255, 255, 255), false);
            lfTextY += KF_SPACING_Y_SMALL;

            CgsCore::SPrintf(lacBuff, sizeof(lacBuff), "JUMPS Total = %d, Num completed = %d",
                mpGameStateModule->GetStuntManager()->GetMaxStuntElementCountByCounty(E_STUNT_ELEMENT_TYPE_JUMP, static_cast<BrnWorld::ECounty>(liCountyIndex)),
                mpGameStateModule->GetProgressionManager()->GetStuntElementCountByCounty(E_STUNT_ELEMENT_TYPE_JUMP, static_cast<BrnWorld::ECounty>(liCountyIndex)));
            lTextPos.Set(lfTextX, lfTextY);
            lpDisplay->DrawText(lacBuff, lTextPos, 16.0f, rw::RGBA(255, 255, 255, 255), false);
            lfTextY += KF_SPACING_Y_SMALL;

            CgsCore::SPrintf(lacBuff, sizeof(lacBuff), "SMASHES Total = %d, Num completed = %d",
                mpGameStateModule->GetStuntManager()->GetMaxStuntElementCountByCounty(E_STUNT_ELEMENT_TYPE_SMASH, static_cast<BrnWorld::ECounty>(liCountyIndex)),
                mpGameStateModule->GetProgressionManager()->GetStuntElementCountByCounty(E_STUNT_ELEMENT_TYPE_SMASH, static_cast<BrnWorld::ECounty>(liCountyIndex)));
            lTextPos.Set(lfTextX, lfTextY);
            lpDisplay->DrawText(lacBuff, lTextPos, 16.0f, rw::RGBA(255, 255, 255, 255), false);
            lfTextY += KF_SPACING_Y_SMALL;

            CgsCore::SPrintf(lacBuff, sizeof(lacBuff), "STUNTS Total = %d, Num completed = %d",
                mpGameStateModule->GetStuntManager()->GetMaxStuntElementCountByCounty(E_STUNT_ELEMENT_TYPE_BILLBOARD, static_cast<BrnWorld::ECounty>(liCountyIndex)),
                mpGameStateModule->GetProgressionManager()->GetStuntElementCountByCounty(E_STUNT_ELEMENT_TYPE_BILLBOARD, static_cast<BrnWorld::ECounty>(liCountyIndex)));
            lTextPos.Set(lfTextX, lfTextY);
            lpDisplay->DrawText(lacBuff, lTextPos, 16.0f, rw::RGBA(255, 255, 255, 255), false);
            lfTextY += KF_SPACING_Y_LARGE;
        }
    }

    // X360 0x82376D68. Render the mode timer/takedown readouts, then the two opt-in debug panels.
    void GameStateDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        if (mbDrawMiscInfo)
        {
            const CgsSystem::TimerStatus* lpSimTimerStatus = mpGameStateModule->mModeManager.mTimerStatusInterface.GetSimTimerStatus();
            if (mpGameStateModule->mModeManager.GetScoringSystem()->HasModeTimeExpired(lpSimTimerStatus->GetTime()))
            {
                lpDisplay->DrawText(KAC_TIME_UP_MESSAGE, Vector2(120.0f, 80.0f), 20.0f, K_START_ROAD_RAGE_MESSAGE_COLOUR, false);
            }
            else if (mpGameStateModule->mModeManager.GetScoringSystem()->IsTimeLimitActive())
            {
                CgsSystem::Time lTimeDisplay;
                CgsSystem::Time lCurrentTime;
                lCurrentTime = mpGameStateModule->mTimerStatusInterface.GetSimTimerStatus()->GetTime();
                lTimeDisplay = mpGameStateModule->mModeManager.GetScoringSystem()->GetModeTimeRemaining(lCurrentTime);
                CgsCore::SPrintf(macScoreText, KI_SCORE_TEXT_LENGTH, "Time remaining %d.%d",
                                 lTimeDisplay.GetSeconds() / 60, lTimeDisplay.GetSeconds() % 60);
                lpDisplay->DrawText(macScoreText, Vector2(120.0f, 80.0f), 20.0f, K_START_ROAD_RAGE_MESSAGE_COLOUR, false);
            }

            if (mpGameStateModule->mModeManager.GetCurrentGameModeType() == GameStateModuleIO::E_MODE_ROAD_RAGE)
            {
                CgsCore::SPrintf(macScoreText, KI_SCORE_TEXT_LENGTH, "Takedowns %d of %d",
                                 mpGameStateModule->mModeManager.GetScoringSystem()->GetRoadRageScoring()->GetNumTakedownsAchieved(),
                                 mpGameStateModule->mModeManager.GetScoringSystem()->GetRoadRageScoring()->GetTargetNumTakedowns());
                lpDisplay->DrawText(macScoreText, Vector2(120.0f, 50.0f), 20.0f, K_START_ROAD_RAGE_MESSAGE_COLOUR, false);
            }
        }

        if (mbShowUpComingRoadRules)
        {
            DrawUpcomingRoads(lpDisplay);
        }
        if (mbDrawStuntBreakdown)
        {
            DrawStuntBreakdown(lpDisplay);
        }
    }

    // X360 0x8236C840. The player-car crash byte comes from the last active-race-car interface;
    // its inline IsPlayerCarCrashing() reproduces the interface sentinel and state-array read.
    // The streaming wait and both component flags gate the automatic DebugInterface acquisition.
    void GameStateDebugComponent::RenderLandmarkDebug() const
    {
        const bool lbPlayerCarIsCrashing =
            mpGameStateModule->mLastActiveRaceCarInterface.IsPlayerCarCrashing();
        if (lbPlayerCarIsCrashing || mpGameStateModule->mbWaitingForStreaming ||
            (!mbDebugThisLandmark && !mbDebugNextLandmark))
        {
            return;
        }

        CgsDev::DebugInterface lDebugInterface;
        // DWARF BrnGameStateDebugComponent.cpp:545..547: lDebugInterface, the const DebugRender
        // reference lDebugRender and a by-value Metrics lMetrics (ARTIST copies the 0x48-byte
        // metrics out of the UI with a memcpy call, 0x8236C8E8, and passes the copy at 0x60(r1)).
        CgsDev::DebugRender& lDebugRender = lDebugInterface.Get2dRender();
        CgsDev::DebugUI::Metrics lMetrics =lDebugInterface.GetUI().GetMetrics();
        if (mbDebugThisLandmark)
        {
            RenderCurrentLandmarkInfo(lDebugRender, lMetrics);
        }
        if (mbDebugNextLandmark)
        {
            RenderNextLandmarkInfo(lDebugRender, lMetrics);
        }
    }

    // X360 0x8236C040. DWARF's locals (_compile/BrnGameStateUnity.cpp:6058): lpTriggerData, lCurrentLandmark,
    // lacBuffer, liLandmarkIndex (the landmark arm) and lCgsID (the third label). K_INVALID_LANDMARK /
    // K_MULTIPLE_LANDMARKS (BrnGameStateTypes.h:78 / :79) are read from .data (0x82CDB9B0 / 0x82CDB9B4) and compared
    // through LandmarkIndex's int32 conversion; ARTIST measures the label's length where it appends the index.
    void GameStateDebugComponent::RenderCurrentLandmarkInfo(
        CgsDev::DebugRender& lDebugRender,
        const CgsDev::DebugUI::Metrics& lMetrics) const
    {
        const BrnTrigger::TriggerData* lpTriggerData = mpGameStateModule->GetTriggerQueryManager()->GetTriggerData();
        LandmarkIndex lCurrentLandmark = mpGameStateModule->GetModeManager()->GetPlayerCurrentLandmark();
        char lacBuffer[KI_LANDMARK_TEXT_LENGTH];
        CgsCore::StrCpy(lacBuffer, KI_LANDMARK_TEXT_LENGTH, "Landmark: ");

        if (lCurrentLandmark == K_INVALID_LANDMARK)
        {
            CgsCore::StrCat(lacBuffer, KI_LANDMARK_TEXT_LENGTH, "None");
        }
        else if (lCurrentLandmark == K_MULTIPLE_LANDMARKS)
        {
            CgsCore::StrCat(lacBuffer, KI_LANDMARK_TEXT_LENGTH, "Multi");
        }
        else
        {
            s32 liLandmarkIndex = lpTriggerData->GetLandmarkFromRegionIndex(lCurrentLandmark)->GetDesignIndex();
            CgsCore::SPrintf(lacBuffer + strlen(lacBuffer), KI_LANDMARK_TEXT_LENGTH - strlen(lacBuffer), "%d", liLandmarkIndex);
        }

        // The label positions are Vector2 temporaries (DWARF lists the Vector2 constructor three times, no local):
        // x = screen width - 30.0f (0x82029F30), y = 145.0f (0x8202E7BC) / 165.0f (0x8202E7B0) / 185.0f (0x8202E7A0);
        // the text size 18.0f is 0x82009B9C.
        lDebugRender.Draw2DTextJustified(lacBuffer, Vector2(lMetrics.mfScreenWidth - 30.0f, 145.0f),
                                         CgsDev::DebugRender::E_JUSTIFY_RIGHT,
                                         18.0f, rw::RGBA(255, 128, 0, 255));
        if (lCurrentLandmark != K_INVALID_LANDMARK && lCurrentLandmark != K_MULTIPLE_LANDMARKS)
        {
            CgsCore::SPrintf(lacBuffer, KI_LANDMARK_TEXT_LENGTH, "ID: %d", static_cast<s32>(lCurrentLandmark));
            // 30.0f is 0x82029F30, 165.0f is 0x8202E7B0.
            lDebugRender.Draw2DTextJustified(lacBuffer, Vector2(lMetrics.mfScreenWidth - 30.0f, 165.0f),
                                             CgsDev::DebugRender::E_JUSTIFY_RIGHT,
                                             18.0f, rw::RGBA(255, 128, 0, 255));

            CgsID lCgsID = lpTriggerData->GetRegion(lCurrentLandmark)->GetId();
            CgsCore::SPrintf(lacBuffer, KI_LANDMARK_TEXT_LENGTH, "CGSID: %u", static_cast<u32>(lCgsID));
            // 30.0f is 0x82029F30, 185.0f is 0x8202E7A0.
            lDebugRender.Draw2DTextJustified(lacBuffer, Vector2(lMetrics.mfScreenWidth - 30.0f, 185.0f),
                                             CgsDev::DebugRender::E_JUSTIFY_RIGHT,
                                             18.0f, rw::RGBA(255, 128, 0, 255));
        }
    }

    // X360 0x8236C3B0. The next landmark is a region-table index in ModeManager's published
    // mode route. ARTIST uses zAxis/wAxis from mPlayerCarTransform and a signed xAxis dot product
    // to place a 60-pixel arrow around (screenWidth-80, 60); its 30-pixel half-length is exact.
    void GameStateDebugComponent::RenderNextLandmarkInfo(
        CgsDev::DebugRender& lDebugRender,
        const CgsDev::DebugUI::Metrics& lMetrics) const
    {
        const ModeManager& lModeManager = mpGameStateModule->mModeManager;
        const Matrix44Affine& lPlayerCarTransform = mpGameStateModule->mPlayerCarTransform;
        char lacBuffer[256];
        u32 luNextPlayerLandmark = static_cast<u8>(lModeManager.GetNextLandmarkIndex(
            static_cast<EGlobalRaceCarIndex>(mpGameStateModule->GetPlayerGlobalRaceCarIndex())));

        if (lModeManager.IsInGameMode() && lModeManager.muNumLandmarks != 0 && luNextPlayerLandmark < lModeManager.muNumLandmarks)
        {
            const BrnTrigger::TriggerData* lpTriggerData = mpGameStateModule->mTriggerQueryManager.GetTriggerData();
            s32 liLandmarkIndex = lpTriggerData->GetLandmarkFromRegionIndex(lModeManager.maLandmarkIndices[luNextPlayerLandmark])->GetDesignIndex();
            bool lbNextIsFinish = (luNextPlayerLandmark == lModeManager.muNumLandmarks);

            if (mbDebugThisLandmark)
            {
                CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "Next LM: %d (%u/%u)", liLandmarkIndex,
                                 luNextPlayerLandmark + 1, lModeManager.muNumLandmarks);
                lDebugRender.Draw2DTextJustified(lacBuffer, Vector2(lMetrics.mfScreenWidth - 30.0f, 125.0f),
                                                 CgsDev::DebugRender::E_JUSTIFY_RIGHT,
                                                 18.0f, rw::RGBA(255, 128, 0, 255));
            }

            const BrnTrigger::Landmark* lpLandmark = lpTriggerData->GetLandmarkFromRegionIndex(lModeManager.maLandmarkIndices[luNextPlayerLandmark]);
            Vector3 lLandmarkPos = lpLandmark->GetBoxRegion()->GetPosition();
            Vector3 lDisplacement = lLandmarkPos - lPlayerCarTransform.wAxis;
            // ARTIST 0x8236C578 vrlimi mask 4: the height is dropped (the Y lane).
            lDisplacement.Y() = 0.0f;

            f32 lfAngleToLandmark = rw::math::vpu::AngleBetweenVectors(lPlayerCarTransform.zAxis, lDisplacement);

            Vector2 lCentre(lMetrics.mfScreenWidth - 80.0f, 60.0f);
            const f32 KF_HALF_ARROW_LENGTH = 30.0f;   // 0x82029F30
            f32 lfSin = rw::math::fpu::Sin(lfAngleToLandmark);
            f32 lfCos = rw::math::fpu::Cos(lfAngleToLandmark);
            f32 lfXSign = rw::math::vpu::Sgn(rw::math::vpu::Dot(lPlayerCarTransform.xAxis, lDisplacement));

            Vector2 lArrowHead(lCentre.GetX() - lfXSign * lfSin * KF_HALF_ARROW_LENGTH, lCentre.GetY() - lfCos * KF_HALF_ARROW_LENGTH);
            Vector2 lArrowStart = lCentre * 2.0f - lArrowHead;
            lDebugRender.Draw2DArrow(lArrowStart, lArrowHead, rw::RGBA(255, 255, 0, 255));

            f32 lfDistance = rw::math::vpu::Magnitude(lDisplacement);
            CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%s: %d M", lbNextIsFinish ? "Finish" : "Next",
                             static_cast<s32>(lfDistance));
            lDebugRender.Draw2DTextJustified(lacBuffer, Vector2(rw::math::vpu::VecFloat(lMetrics.mfScreenWidth - 50.0f), lCentre.GetY() + 45.0f),
                                             CgsDev::DebugRender::E_JUSTIFY_CENTRE,
                                             18.0f, rw::RGBA(255, 128, 0, 255));
        }
    }

}
