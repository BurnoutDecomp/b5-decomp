#include "GameSource/GameState/ModeManager/Debug/BrnModeManagerDebugComponent.h"
#include "GameSource/GameState/ModeManager/BrnModeManager.h"   // [stuntrace waveB] moved here out
                                                               // of the component header to break the
                                                               // embed cycle; this TU needs the real type.
#include "GameSource/GameState/ModeManager/Scoring/BrnStuntModeScoring.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/System/Timer/CgsTime.h"
#include "GameSource/GameState/BrnGameStateModule.h"
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h"

#include <stdlib.h>   // qsort

// Reconstructed from BURNOUT_X360_ARTIST.XEX. The mode-manager debug menu registers a handful of
// mode tunables (its own + the mode manager's + some global marked-man tweaks) and an "end event"
// action with the real CgsDev::DebugComponent debug-menu API (RegisterVariable / SetRange /
// RegisterFunction). The X360 issues these through the (unnamed) DebugComponent registration
// helpers; they are the base-class methods reconstructed in CgsDebugComponent.h, called by name.

namespace BrnGameState
{
    // DWARF BrnModeManagerDebugComponent.cpp:61..:64. The two Vector2 positions are the only dynamic initialisers of the
    // file's constant block (ARTIST 0x82C4CB58 / 0x82C4CB98, dests 0x82FADC40 / 0x82FADAD0): (1030, 350) from flt_82020F34 /
    // flt_82021398 and (1030, 370). Nothing in the image reads either global (no reader), so the proof is DWARF's order
    // between its named neighbours plus the exact bodies.
    // The floats are DWARF :35..:62 in declaration order, ARTIST's .rdata run 0x82020EF8..0x82020F38 (most have no reader left).
    // The colours are the values of the PS3 build's initialiser (0x1D3988 there).
    static const rw::RGBA KU_TEMP_BACKGROUND_COLOUR(0, 0, 0, 80); // :34
    static const f32 KF_TEMP_PLAYER_LIST_SIZE         = 20.0f;         // :35, 0x82020EF8
    static const f32 KF_TEMP_PLAYER_LIST_ROW_GAP      = 4.0f;          // :36, 0x82020EFC
    static const f32 KF_TEMP_PLAYER_LIST_COLUMN_GAP   = 4.0f;          // :37, 0x82020F00
    static const rw::RGBA KU_TEMP_PLAYER_LIST_COLOUR(255, 255, 255, 255); // :38
    static const rw::RGBA KU_TEMP_PLAYER_LIST_RED_TEAM_COLOUR(255, 16, 0, 255); // :39
    static const rw::RGBA KU_TEMP_PLAYER_LIST_BLUE_TEAM_COLOUR(0, 64, 255, 255); // :40
    static const f32 KF_TEMP_PLAYER_LIST_POS_X        = 50.0f;         // :41, 0x82020F04
    static const f32 KF_TEMP_PLAYER_LIST_POS_Y        = 300.0f;        // :42, 0x82020F08
    static const f32 KF_TEMP_PLAYER_TEAM_STATUS_SIZE  = 35.0f;         // :44, 0x82020F0C
    static const f32 KF_TEMP_PLAYER_TEAM_STATUS_POS_X = 420.0f;        // :45, 0x82020F10
    static const f32 KF_TEMP_PLAYER_TEAM_STATUS_POS_Y = 70.0f;         // :46, 0x82020F14
    static const rw::RGBA KU_TEMP_PLAYER_TEAM_STATUS_ELIMINATED_COLOUR(0, 255, 0, 255); // :47
    static const rw::RGBA KU_TEMP_PLAYER_TEAM_STATUS_RED_TEAM_COLOUR(255, 16, 0, 255); // :48
    static const rw::RGBA KU_TEMP_PLAYER_TEAM_STATUS_BLUE_TEAM_COLOUR(0, 64, 255, 255); // :49
    static const f32 KF_TEMP_METRES_TO_FEET           = 3.28084f;      // :50, 0x82020F18 (4051F948)
    static const f32 KF_TEMP_METRES_TO_MILES          = 0.000621371204f;   // :51, 0x82020F1C (3A22E384)
    static const f32 KF_TEMP_LEADER_POS_X             = 50.0f;         // :53, 0x82020F20
    static const f32 KF_TEMP_LEADER_POS_Y             = 100.0f;        // :54, 0x82020F24
    static const f32 KF_TEMP_LEADER_SIZE              = 20.0f;         // :55, 0x82020F28
    static const rw::RGBA KU_TEMP_PLAYER_LEADER_COLOUR(255, 255, 255, 255); // :56
    static const f32 KF_TEMP_TIMER_SIZE               = 20.0f;         // :58, 0x82020F2C
    static const f32 KF_TEMP_LEADER_GAP               = 2.0f;          // :59, 0x82020F30
    static const rw::RGBA KU_TEMP_TIMER_COLOUR(255, 255, 255, 255); // :60
    static const f32 KF_TEMP_TIMER_POS_X              = 1030.0f;       // :61, 0x82020F34
    static const f32 KF_TEMP_TIMER_POS_Y              = 350.0f;        // :62, 0x82020F38
    static const Vector2 K_TEMP_TIMER_POS( KF_TEMP_TIMER_POS_X, KF_TEMP_TIMER_POS_Y );                 // :63
    static const Vector2 K_TEMP_TIMER_POS_TARGET( KF_TEMP_TIMER_POS_X, 370.0f );                       // :64
    static const s32 KI_TEMP_DEBUG_TEXT_LENGTH = 200;                                                   // :65

    // DWARF BrnModeManagerDebugComponent.cpp:91.
    struct PlayerInfoStruct
    {
        s32                               miPlayerStatusDataIndex;   // :92
        GameStateModuleIO::EGameModeType  meGameModeType;            // :93
        f32                               mfDistanceToFinish;        // :96
        GameStateModuleIO::EPlayerTeam    mePlayerTeam;              // :100
        s32                               miCheckpointsVisited;      // :101
        f32                               mfDistanceToPlayer;        // :102
    };

    // DWARF :114. In Burning Home Run the team, the checkpoints and the distance to the player decide, else the distance to the finish.
    s32 DebugComparePlayers(const void* lpData1, const void* lpData2)
    {
        const PlayerInfoStruct* lpA = static_cast<const PlayerInfoStruct*>(lpData1);
        const PlayerInfoStruct* lpB = static_cast<const PlayerInfoStruct*>(lpData2);

        if (lpA->meGameModeType == GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN)
        {
            if (lpA->mePlayerTeam > lpB->mePlayerTeam)
                return -1;
            if (lpA->mePlayerTeam < lpB->mePlayerTeam)
                return 1;

            if (lpA->miCheckpointsVisited > lpB->miCheckpointsVisited)
                return -1;
            if (lpA->miCheckpointsVisited < lpB->miCheckpointsVisited)
                return 1;

            if (lpA->mfDistanceToPlayer < lpB->mfDistanceToPlayer)
                return -1;
            if (lpA->mfDistanceToPlayer > lpB->mfDistanceToPlayer)
                return 1;
            return 0;
        }

        if (lpA->mfDistanceToFinish > lpB->mfDistanceToFinish)
            return 1;
        if (lpA->mfDistanceToFinish < lpB->mfDistanceToFinish)
            return -1;

        if (lpA->miPlayerStatusDataIndex > lpB->miPlayerStatusDataIndex)
            return 1;
        if (lpA->miPlayerStatusDataIndex < lpB->miPlayerStatusDataIndex)
            return -1;
        return 0;
    }

    // ARTIST dword_82CDB7BC..82CDB7C8. These are the live marked-man debug
    // tweakables registered by OnActivate, with their exact image initialisers.
    s32 giMarkedManMinOpponentCount = 2;
    s32 giMarkedManMaxOpponentCount = 4;
    f32 gfMarkedManMinRampTime = 5.0f;
    f32 gfMarkedManMaxRampTime = 5.0f;

    // DWARF BrnModeManagerDebugComponent.cpp:200: no StrStream local, i.e. no assert. ARTIST has no out-of-line copy: the
    // four stores sit inline in ModeManager::Construct (0x82340034..0x82340054).
    void ModeManagerDebugComponent::Construct(ModeManager* lpModeManager)
    {
        mpModeManager = lpModeManager;
        mbShowModeInfo = false;
        mbInfiniteLives = false;
        miFinishPosition = 1;
    }

    // DWARF BrnModeManagerDebugComponent.cpp:217. ARTIST has no out-of-line copy: ModeManager::Destruct
    // (0x823406E0) holds the store at +0xC (0x82340708) and the base teardown call (0x8234070C).
    void ModeManagerDebugComponent::Destruct()
    {
        mpModeManager = 0;
        CgsDev::DebugComponent::Destruct();
    }

    const char* ModeManagerDebugComponent::GetName() const
    {
        return "Mode Manager";
    }

    void ModeManagerDebugComponent::OnActivate()
    {
        RegisterVariable(mpModeManager->GetScoringSystem()->GetStuntScorer()->GetEndlessStuntRunFlag(),
                         "Endless Stunt Run");
        RegisterVariable(&mbInfiniteLives, "Infinite lives");
        RegisterVariable(&mbShowModeInfo, "Show mode info");
        RegisterVariable(&mpModeManager->mbWinIfSecond, "Win if second");
        RegisterVariable(&giMarkedManMinOpponentCount, "Marked man tweaks", "Min opponent count");
        RegisterVariable(&giMarkedManMaxOpponentCount, "Marked man tweaks", "Max opponent count");
        RegisterVariable(&gfMarkedManMinRampTime, "Marked man tweaks", "Min ramp time");
        RegisterVariable(&gfMarkedManMaxRampTime, "Marked man tweaks", "Max ramp time");
        RegisterVariable(&miFinishPosition, "Finish Position");
        SetRange(&miFinishPosition, 1, 8);
        RegisterFunction(&ModeManagerDebugComponent::FinshMode, this, "End Current Event");
    }

    // X360 0x8231EC30. This deliberately reads the live mode/scorer objects rather than
    // caching values: the original HUD is a direct diagnostic view of the current frame.
    void ModeManagerDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        // The text column (50.0f, 0x820138DC) and size (16.0f, 0x82004000) are pool literals in ARTIST, not named constants.
        // KU_TEXT_COLOUR retired (no DWARF name): its 5 use(s) spell rw::RGBA(255, 255, 255, 255), the immediate the u32 constant gave

        if (mbShowModeInfo)
        {
            CgsDev::SimpleStrStream lStrStream;

            // The strings sit at 0x820247E8..0x82024810. The colour is white (r8 = -1), the text size 16 (0x82004000),
            // x 50 (0x820138DC) and the line heights are at 0x820049E0, 0x82004A28, 0x82013FBC and 0x82020A70.
            if (mpModeManager->mpCurrentGameMode != 0)
            {
                const GameStateModuleIO::EGameModeState leState = mpModeManager->GetCurrentGameModeState();   // DWARF :302
                lStrStream << mpModeManager->mpCurrentGameMode->GetName() << " state: " << leState << "\n";
                lpDisplay->DrawText(lStrStream.GetBuffer(), 50.0f, 100.0f, 16.0f, rw::RGBA(255, 255, 255, 255));

                lStrStream.Reset();
                lStrStream << "Traffic level: " << mpModeManager->mCurrentGameModeParams.mfTrafficDensityScale;
                lpDisplay->DrawText(lStrStream.GetBuffer(), 50.0f, 120.0f, 16.0f, rw::RGBA(255, 255, 255, 255));

                lStrStream.Reset();
                lStrStream << "Rank ratio: " << mpModeManager->mCurrentGameModeParams.mfProgressionRankAsRatio;
                lpDisplay->DrawText(lStrStream.GetBuffer(), 50.0f, 140.0f, 16.0f, rw::RGBA(255, 255, 255, 255));
            }
            else
            {
                lStrStream << "No mode";
                lpDisplay->DrawText(lStrStream.GetBuffer(), 50.0f, 140.0f, 16.0f, rw::RGBA(255, 255, 255, 255));
            }

            // One statement per value (PS3 :325..:337): each stream starts again from lStrStream.
            if (mpModeManager->meCurrentGameModeType == GameStateModuleIO::E_MODE_ROAD_RAGE)
            {
                lStrStream.Reset();
                lStrStream << "Madness: " << mpModeManager->mRoadRage.GetRoadRageMadness();
                lStrStream << ", madness ratio: " << mpModeManager->mRoadRage.GetRoadRageMadnessRatio();
                lpDisplay->DrawText(lStrStream.GetBuffer(), 50.0f, 160.0f, 16.0f, rw::RGBA(255, 255, 255, 255));
            }
            else if (mpModeManager->meCurrentGameModeType == GameStateModuleIO::E_MODE_MARKED_MAN)
            {
                lStrStream.Reset();
                lStrStream << "Opponent count: " << mpModeManager->mSurvivor.GetBroadcastOpponentCount();
                lStrStream << ", max ramp timer: " << mpModeManager->mSurvivor.GetMaxRampTimer();
                lStrStream << ", ramp timer: " << mpModeManager->mSurvivor.GetRampTimer();
                lpDisplay->DrawText(lStrStream.GetBuffer(), 50.0f, 160.0f, 16.0f, rw::RGBA(255, 255, 255, 255));
            }
            else if (mpModeManager->meCurrentGameModeType == GameStateModuleIO::E_MODE_STUNT_ATTACK ||
                     GameStateModuleIO::IsOnlineStuntRun(mpModeManager->meCurrentGameModeType))
            {
                lStrStream.Reset();
                lStrStream << "Combo time: " << mpModeManager->mScoringSystem.GetStuntScorer()->GetComboActiveTimer();
                lStrStream << ", billboards: " << mpModeManager->mScoringSystem.GetStuntScorer()->GetBillboardStuntCount();
                lpDisplay->DrawText(lStrStream.GetBuffer(), 50.0f, 160.0f, 16.0f, rw::RGBA(255, 255, 255, 255));
            }

            // X360-only: the per-car online stunt scores. ARTIST reads the record without a test (0x8231EFF0..0x8231EFF8)
            // and walks the index with the BurnoutConstants.h:39 increment.
            if (GameStateModuleIO::IsOnlineStuntRun(mpModeManager->meCurrentGameModeType))
            {
                lStrStream.Reset();
                for (EActiveRaceCarIndex leCar = E_ACTIVE_RACE_CAR_INDEX_0;
                     leCar < static_cast<s32>(mpModeManager->mScoringSystem.GetNumberOfActiveCars()); leCar++)
                {
                    lStrStream << mpModeManager->mScoringSystem.GetCarData(leCar)->GetScoreData()->GetOnlineStuntScore() << " ";
                }
                lpDisplay->DrawText(lStrStream.GetBuffer(), 50.0f, 160.0f, 16.0f, rw::RGBA(255, 255, 255, 255));
            }
        }

        if (mbInfiniteLives)
        {
            mpModeManager->mScoringSystem.ResetRoadRageCrashesForPlayer();
        }
    }

    // One cell of the player list: eliminated mark, name, headset, marked man, distance, checkpoints. DWARF :363.
    void ModeManagerDebugComponent::DebugGetPlayerListTableEntry(
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpPlayerStatus,
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpLocalPlayerStatus,
        ScoringSystem* lpScoringSystem, s32 liRow, s32 liColumn, char* lpcTextOut, rw::RGBA* lpRGBAOut)
    {
        switch (liColumn)
        {
        case 0:
            *lpRGBAOut = KU_TEMP_PLAYER_LIST_COLOUR;
            // ARTIST keeps the elimination in the score record where the PS3 build has a player status.
            if (mpModeManager->GetScoringSystem()->GetCarData(lpPlayerStatus->meActiveRaceCarIndex)->GetScoreData()->GetEliminated())
                strcpy(lpcTextOut, "X");
            else
                strcpy(lpcTextOut, " ");
            break;

        case 1:
            switch (lpScoringSystem->GetPlayerTeam(lpPlayerStatus->meActiveRaceCarIndex))
            {
            case GameStateModuleIO::E_PLAYER_TEAM_RED_TEAM:
                *lpRGBAOut = KU_TEMP_PLAYER_LIST_RED_TEAM_COLOUR;
                break;
            case GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM:
                *lpRGBAOut = KU_TEMP_PLAYER_LIST_BLUE_TEAM_COLOUR;
                break;
            default:
                *lpRGBAOut = KU_TEMP_PLAYER_LIST_COLOUR;
                break;
            }
            CgsCore::StrCpy(lpcTextOut, KI_TEMP_DEBUG_TEXT_LENGTH, lpPlayerStatus->mPlayerName.GetPlayerName());
            break;

        case 2:
            switch (lpPlayerStatus->meVOIPStatus)
            {
            case 1:
                strcpy(lpcTextOut, "-");
                break;
            case 2:
                strcpy(lpcTextOut, "!");
                break;
            default:
                strcpy(lpcTextOut, " ");
                break;
            }
            *lpRGBAOut = KU_TEMP_PLAYER_LIST_COLOUR;
            break;

        case 3:
            if (lpLocalPlayerStatus->meMarkedManActiveRaceCarIndex == lpPlayerStatus->meActiveRaceCarIndex)
                strcpy(lpcTextOut, "M");
            else
                lpcTextOut[0] = '\0';
            *lpRGBAOut = KU_TEMP_PLAYER_LIST_COLOUR;
            break;

        case 4:
        {
            f32 lfMetres;   // DWARF :441

            *lpRGBAOut = KU_TEMP_PLAYER_LIST_COLOUR;
            if (lpScoringSystem->GetPlayerTeam(lpLocalPlayerStatus->meActiveRaceCarIndex) == GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM)
            {
                lfMetres = -1.0f;
            }
            else
            {
                switch (mpModeManager->GetCurrentGameModeType())
                {
                case GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN:
                case GameStateModuleIO::E_MODE_ONLINE_FREE_BURN:
                case GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY:
                    if (lpLocalPlayerStatus->meActiveRaceCarIndex == lpPlayerStatus->meActiveRaceCarIndex)
                        lfMetres = -1.0f;
                    else
                        lfMetres = mpModeManager->GetScoringSystem()->GetRaceCarDistanceToPlayer(lpPlayerStatus->meActiveRaceCarIndex);
                    break;
                default:
                    lfMetres = mpModeManager->GetScoringSystem()->GetRaceCarDistanceToFinish(lpPlayerStatus->meActiveRaceCarIndex);
                    break;
                }
            }

            if (lfMetres < 0.0f)
                strcpy(lpcTextOut, "---");
            else
                DebugGetDistanceString(lpcTextOut, lfMetres);
            break;
        }

        case 5:
            *lpRGBAOut = KU_TEMP_PLAYER_LIST_COLOUR;
            if (mpModeManager->GetCurrentGameModeType() == GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN)
                CgsCore::SPrintf(lpcTextOut, KI_TEMP_DEBUG_TEXT_LENGTH, "%d/%d",
                                 lpScoringSystem->GetOnlineLandmarksVisited(lpPlayerStatus->meActiveRaceCarIndex),
                                 lpScoringSystem->GetTotalOnlineLandmarks());
            else
                lpcTextOut[0] = '\0';
            break;
        }
    }

    // DWARF :536. The players sorted by DebugComparePlayers, one column of the table at a time.
    void ModeManagerDebugComponent::DebugRenderOnlinePlayerList(
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusInterface* lpPlayerStatusInterface)
    {
        CgsDev::DebugInterface lDebugInterface;                                                 // :538
        Vector2 lPos;                                                                           // :539
        Vector2 lSize;                                                                          // :540
        rw::RGBA lColour;                                                                       // :541
        f32 lfWidth;                                                                            // :542
        f32 lfMaxWidth;                                                                         // :543
        char lacText[KI_TEMP_DEBUG_TEXT_LENGTH + 1];                                            // :544
        s32 liColumn;                                                                           // :545
        s32 liRow;                                                                              // :546
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpLocalPlayerStatus;      // :547
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpPlayerStatus;           // :548
        s32 liIndex;                                                                            // :549
        s32 liPlayerStatusDataIndex;                                                            // :550
        PlayerInfoStruct laPlayerInfo[8];                                                       // :551

        if (lpPlayerStatusInterface->GetNumPlayers() <= 0)
            return;

        for (liIndex = 0; liIndex < lpPlayerStatusInterface->GetNumPlayers(); ++liIndex)
        {
            lpPlayerStatus = lpPlayerStatusInterface->GetPlayerStatusData(liIndex);
            laPlayerInfo[liIndex].miPlayerStatusDataIndex = liIndex;
            laPlayerInfo[liIndex].mfDistanceToFinish = mpModeManager->GetScoringSystem()->GetRaceCarDistanceToFinish(lpPlayerStatus->meActiveRaceCarIndex);
            laPlayerInfo[liIndex].meGameModeType = mpModeManager->GetCurrentGameModeType();
            laPlayerInfo[liIndex].mePlayerTeam = mpModeManager->GetScoringSystem()->GetPlayerTeam(lpPlayerStatus->meActiveRaceCarIndex);
            laPlayerInfo[liIndex].mfDistanceToPlayer = mpModeManager->GetScoringSystem()->GetRaceCarDistanceToPlayer(lpPlayerStatus->meActiveRaceCarIndex);
            laPlayerInfo[liIndex].miCheckpointsVisited = mpModeManager->GetScoringSystem()->GetOnlineLandmarksVisited(lpPlayerStatus->meActiveRaceCarIndex);
        }
        qsort(laPlayerInfo, lpPlayerStatusInterface->GetNumPlayers(), sizeof(PlayerInfoStruct), &DebugComparePlayers);

        lpLocalPlayerStatus = lpPlayerStatusInterface->GetPlayerStatusDataByActiveRaceCarIndex(
            mpModeManager->mpGameStateModule->GetPlayerActiveRaceCarIndex());
        CGS_ASSERT(lpLocalPlayerStatus != 0, "lpLocalPlayerStatus!=NULL");                      // :577

        lPos.Set(KF_TEMP_PLAYER_LIST_POS_X, KF_TEMP_PLAYER_LIST_POS_Y);
        lSize.Set(280.0f, static_cast<f32>(lpPlayerStatusInterface->GetNumPlayers()) * (KF_TEMP_PLAYER_LIST_SIZE + KF_TEMP_PLAYER_LIST_ROW_GAP));
        lDebugInterface.Get2dRender().Draw2DBox(lPos, lSize, KU_TEMP_BACKGROUND_COLOUR);
        lPos.Set(lPos.X() + KF_TEMP_PLAYER_LIST_ROW_GAP * 0.5f, lPos.Y() + KF_TEMP_PLAYER_LIST_ROW_GAP * 0.5f);

        for (liColumn = 0; liColumn < 6; ++liColumn)
        {
            lfMaxWidth = 0.0f;
            for (liRow = 0; liRow < lpPlayerStatusInterface->GetNumPlayers(); ++liRow)
            {
                liPlayerStatusDataIndex = laPlayerInfo[liRow].miPlayerStatusDataIndex;
                lpPlayerStatus = lpPlayerStatusInterface->GetPlayerStatusData(liPlayerStatusDataIndex);
                DebugGetPlayerListTableEntry(lpPlayerStatus, lpLocalPlayerStatus, mpModeManager->GetScoringSystem(), liRow, liColumn, lacText, &lColour);
                lDebugInterface.Get2dRender().Draw2DText(lacText, lPos, KF_TEMP_PLAYER_LIST_SIZE, lColour);
                lfWidth = static_cast<f32>(strlen(lacText)) * KF_TEMP_PLAYER_LIST_SIZE * 0.5f;
                lPos.SetY(lPos.Y() + KF_TEMP_PLAYER_LIST_SIZE + KF_TEMP_PLAYER_LIST_ROW_GAP);
                lfMaxWidth = rw::math::fpu::Max(lfMaxWidth, lfWidth);
            }
            lPos.Set(static_cast<f32>(lPos.X()) + lfMaxWidth + KF_TEMP_PLAYER_LIST_COLUMN_GAP, KF_TEMP_PLAYER_LIST_POS_Y);
        }
    }

    // DWARF :629. Which side the local player is on.
    void ModeManagerDebugComponent::DebugRenderOnlinePlayerTeamStatus(
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusInterface* lpPlayerStatusInterface)
    {
        CgsDev::DebugInterface lDebugInterface;                                                 // :631
        Vector2 lPos;                                                                           // :632
        rw::RGBA lColour;                                                                       // :633
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpLocalPlayerStatus;      // :634
        const char* lpcText;                                                                    // :635

        if (lpPlayerStatusInterface->GetNumPlayers() <= 0)
            return;
        if (mpModeManager->GetCurrentGameModeType() != GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE &&
            mpModeManager->GetCurrentGameModeType() != GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN &&
            mpModeManager->GetCurrentGameModeType() != GameStateModuleIO::E_MODE_ONLINE_FUGITIVE)
            return;

        lpLocalPlayerStatus = lpPlayerStatusInterface->GetPlayerStatusDataByActiveRaceCarIndex(
            mpModeManager->mpGameStateModule->GetPlayerActiveRaceCarIndex());
        lPos.Set(KF_TEMP_PLAYER_TEAM_STATUS_POS_X, KF_TEMP_PLAYER_TEAM_STATUS_POS_Y);
        lpcText = 0;

        if (mpModeManager->GetScoringSystem()->GetCarData(mpModeManager->mpGameStateModule->GetPlayerActiveRaceCarIndex())->GetScoreData()->GetEliminated())
            return;

        switch (mpModeManager->GetScoringSystem()->GetPlayerTeam(mpModeManager->mpGameStateModule->GetPlayerActiveRaceCarIndex()))
        {
        case GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM:
            switch (mpModeManager->GetCurrentGameModeType())
            {
            case GameStateModuleIO::E_MODE_ONLINE_FUGITIVE:
                lpcText = "FUGITIVE";
                break;
            case GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN:
            case GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE:
                break;
            default:
                CGS_ASSERT_STREAM(false, "Invalid game mode type " << mpModeManager->GetCurrentGameModeType() << "\n");   // :686
                break;
            }
            lColour = KU_TEMP_PLAYER_TEAM_STATUS_BLUE_TEAM_COLOUR;
            break;

        case GameStateModuleIO::E_PLAYER_TEAM_RED_TEAM:
            switch (mpModeManager->GetCurrentGameModeType())
            {
            case GameStateModuleIO::E_MODE_ONLINE_FUGITIVE:
                lpcText = "HUNTER";
                break;
            case GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN:
            case GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE:
                break;
            default:
                CGS_ASSERT_STREAM(false, "Invalid game mode type " << mpModeManager->GetCurrentGameModeType() << "\n");   // :715
                break;
            }
            lColour = KU_TEMP_PLAYER_TEAM_STATUS_RED_TEAM_COLOUR;
            break;

        default:
            break;
        }

        if (lpcText != 0)
        {
            Vector2 lSize;                                                                      // :733

            // The width takes 20 a letter although the text is KF_TEMP_PLAYER_TEAM_STATUS_SIZE high (PS3 0x20ACA8).
            lSize.Set(static_cast<f32>(strlen(lpcText)) * 20.0f + 3.0f, KF_TEMP_PLAYER_TEAM_STATUS_SIZE + 3.0f);
            lDebugInterface.Get2dRender().Draw2DBox(lPos, lSize, KU_TEMP_BACKGROUND_COLOUR);
            lPos.Set(lPos.X() + 3.0f, lPos.Y() + 3.0f);
            lDebugInterface.Get2dRender().Draw2DText(lpcText, lPos, KF_TEMP_PLAYER_TEAM_STATUS_SIZE, lColour);
        }
    }

    // DWARF :756. The best placed player outside the red team and the distance that player has left.
    void ModeManagerDebugComponent::DebugRenderOnlineLeader(
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusInterface* lpPlayerStatusInterface)
    {
        CgsDev::DebugInterface lDebugInterface;                                                 // :758
        Vector2 lPos;                                                                           // :759
        Vector2 lSize;                                                                          // :760
        rw::RGBA lColour;                                                                       // :761
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpLocalPlayerStatus;      // :762
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpPlayerStatus;           // :763
        s32 liLeaderRaceCarIndex;                                                               // :764
        char lacText[KI_TEMP_DEBUG_TEXT_LENGTH];                                                // :765
        s32 liIndex;                                                                            // :766
        u32 luBestRaceCarPosition;                                                              // :767
        GameStateModuleIO::EGameModeType leGameModeType = mpModeManager->GetCurrentGameModeType(); // :768

        if (lpPlayerStatusInterface->GetNumPlayers() <= 0)
            return;
        if (leGameModeType != GameStateModuleIO::E_MODE_ONLINE_RACE &&
            leGameModeType != GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE &&
            leGameModeType != GameStateModuleIO::E_MODE_ONLINE_FUGITIVE)
            return;

        lpLocalPlayerStatus = lpPlayerStatusInterface->GetPlayerStatusData(mpModeManager->mpGameStateModule->GetPlayerActiveRaceCarIndex());
        lPos.Set(KF_TEMP_LEADER_POS_X, KF_TEMP_LEADER_POS_Y);
        lColour = KU_TEMP_PLAYER_LEADER_COLOUR;

        liLeaderRaceCarIndex = 0;
        luBestRaceCarPosition = 9999;
        for (liIndex = 0; liIndex < lpPlayerStatusInterface->GetNumPlayers(); ++liIndex)
        {
            lpPlayerStatus = lpPlayerStatusInterface->GetPlayerStatusData(liIndex);
            if (mpModeManager->GetScoringSystem()->GetPlayerTeam(lpPlayerStatus->meActiveRaceCarIndex) != GameStateModuleIO::E_PLAYER_TEAM_RED_TEAM &&
                mpModeManager->GetScoringSystem()->GetCarRacePosition(lpPlayerStatus->meActiveRaceCarIndex) < luBestRaceCarPosition)
            {
                luBestRaceCarPosition = mpModeManager->GetScoringSystem()->GetCarRacePosition(lpPlayerStatus->meActiveRaceCarIndex);
                liLeaderRaceCarIndex = liIndex;
            }
        }

        lSize.Set(103.0f, 3.0f * (KF_TEMP_LEADER_SIZE + KF_TEMP_LEADER_GAP));
        lDebugInterface.Get2dRender().Draw2DBox(lPos, lSize, KU_TEMP_BACKGROUND_COLOUR);
        lPos.Set(lPos.X() + KF_TEMP_LEADER_GAP * 0.5f, lPos.Y() + KF_TEMP_LEADER_GAP * 0.5f);

        lpPlayerStatus = lpPlayerStatusInterface->GetPlayerStatusData(liLeaderRaceCarIndex);
        if (mpModeManager->mpGameStateModule->GetPlayerActiveRaceCarIndex() != liLeaderRaceCarIndex)
            lDebugInterface.Get2dRender().Draw2DText(lpPlayerStatus->mPlayerName.GetPlayerName(), lPos, KF_TEMP_LEADER_SIZE, lColour);

        lPos.SetY(lPos.Y() + KF_TEMP_LEADER_SIZE + KF_TEMP_LEADER_GAP);
        DebugGetDistanceString(lacText, mpModeManager->GetScoringSystem()->GetRaceCarDistanceToFinish(lpPlayerStatus->meActiveRaceCarIndex));
        lDebugInterface.Get2dRender().Draw2DText(lacText, lPos, KF_TEMP_LEADER_SIZE, lColour);

        lPos.SetY(lPos.Y() + KF_TEMP_LEADER_SIZE);
        lDebugInterface.Get2dRender().Draw2DText("to finish", lPos, KF_TEMP_LEADER_SIZE, lColour);
    }

    // DWARF :860. Minutes, seconds and hundredths; the fraction is printed without its leading zero.
    void ModeManagerDebugComponent::DebugRenderOnlineTimer(CgsSystem::Time lCurrentTime)
    {
        CgsDev::DebugInterface lDebugInterface;   // :862
        char lacText[16];                         // :863
        char lacSecondsFractionText[6];           // :864
        s32 liMinutes;                            // :865
        s32 liSeconds;                            // :866
        Vector2 lPos;                             // :867
        Vector2 lSize;                            // :868

        liMinutes = lCurrentTime.GetSeconds() / 60;
        liSeconds = lCurrentTime.GetSeconds() % 60;
        CgsCore::SPrintf(lacSecondsFractionText, sizeof(lacSecondsFractionText), "%.2f", lCurrentTime.GetFraction());
        CgsCore::SPrintf(lacText, sizeof(lacText), "%02i:%02i%s", liMinutes, liSeconds, &lacSecondsFractionText[1]);

        lPos = K_TEMP_TIMER_POS;
        lSize.Set(static_cast<f32>(strlen(lacText)) * (KF_TEMP_TIMER_SIZE * 0.5f) + 3.0f, KF_TEMP_TIMER_SIZE + 3.0f);
        lDebugInterface.Get2dRender().Draw2DBox(lPos, lSize, KU_TEMP_BACKGROUND_COLOUR);
        lPos.Set(lPos.X() + 3.0f, lPos.Y() + 3.0f);
        lDebugInterface.Get2dRender().Draw2DText(lacText, lPos, KF_TEMP_TIMER_SIZE, KU_TEMP_TIMER_COLOUR);
    }

    // DWARF :900. The time so far and the target below it, which shows the current time's hundredths (PS3 0x1D3160).
    void ModeManagerDebugComponent::DebugRenderEventTimer(CgsSystem::Time lCurrentTime, CgsSystem::Time lTargetTime)
    {
        CgsDev::DebugInterface lDebugInterface;   // :902
        char lacText[16];                         // :903
        char lacSecondsFractionText[6];           // :904
        s32 liMinutes;                            // :905
        s32 liSeconds;                            // :906
        Vector2 lPos;                             // :907
        Vector2 lSize;                            // :908

        liMinutes = lCurrentTime.GetSeconds() / 60;
        liSeconds = lCurrentTime.GetSeconds() % 60;
        CgsCore::SPrintf(lacSecondsFractionText, sizeof(lacSecondsFractionText), "%.2f", lCurrentTime.GetFraction());
        CgsCore::SPrintf(lacText, sizeof(lacText), "%02i:%02i%s", liMinutes, liSeconds, &lacSecondsFractionText[1]);

        lPos = K_TEMP_TIMER_POS;
        lSize.Set(static_cast<f32>(strlen(lacText)) * (KF_TEMP_TIMER_SIZE * 0.5f) + 3.0f, KF_TEMP_TIMER_SIZE + 3.0f);
        lDebugInterface.Get2dRender().Draw2DBox(lPos, lSize, KU_TEMP_BACKGROUND_COLOUR);
        lPos.Set(lPos.X() + 3.0f, lPos.Y() + 3.0f);
        lDebugInterface.Get2dRender().Draw2DText(lacText, lPos, KF_TEMP_TIMER_SIZE, KU_TEMP_TIMER_COLOUR);

        liMinutes = lTargetTime.GetSeconds() / 60;
        liSeconds = lTargetTime.GetSeconds() % 60;
        CgsCore::SPrintf(lacSecondsFractionText, sizeof(lacSecondsFractionText), "%.2f", lCurrentTime.GetFraction());
        CgsCore::SPrintf(lacText, sizeof(lacText), "%02i:%02i%s", liMinutes, liSeconds, &lacSecondsFractionText[1]);

        lPos = K_TEMP_TIMER_POS_TARGET;
        lSize.Set(static_cast<f32>(strlen(lacText)) * (KF_TEMP_TIMER_SIZE * 0.5f) + 3.0f, KF_TEMP_TIMER_SIZE + 3.0f);
        lDebugInterface.Get2dRender().Draw2DBox(lPos, lSize, KU_TEMP_BACKGROUND_COLOUR);
        lPos.Set(lPos.X() + 3.0f, lPos.Y() + 3.0f);
        lDebugInterface.Get2dRender().Draw2DText(lacText, lPos, KF_TEMP_TIMER_SIZE, KU_TEMP_TIMER_COLOUR);
    }

    // DWARF :962. Feet in steps of fifty up to 950, miles beyond.
    void ModeManagerDebugComponent::DebugGetDistanceString(char* lpcTextOut, f32 lfMetres)
    {
        f32 lfFeet  = lfMetres * KF_TEMP_METRES_TO_FEET;    // :964
        f32 lfMiles = lfMetres * KF_TEMP_METRES_TO_MILES;   // :965

        if (lfFeet > 950.0f)
        {
            CgsCore::SPrintf(lpcTextOut, 20, "%.1fmi", lfMiles);
        }
        else
        {
            s32 liFeet = ((static_cast<s32>(lfFeet) + 49) / 50) * 50;   // :976
            CgsCore::SPrintf(lpcTextOut, 20, "%dft", liFeet);
        }
        lpcTextOut[20] = '\0';
    }

    // Force the current event to finish at the menu-selected finishing position.
    void ModeManagerDebugComponent::FinshMode(void* lpData)
    {
        static_cast<ModeManagerDebugComponent*>(lpData)->mpModeManager->FinishCurrentModeNextUpdateWithFinishPosition(
            static_cast<ModeManagerDebugComponent*>(lpData)->miFinishPosition);
    }
}
