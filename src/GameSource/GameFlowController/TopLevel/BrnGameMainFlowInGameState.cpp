#include "GameSource/GameFlowController/TopLevel/BrnGameMainFlowStates.h"
#include "GameSource/GameFlowController/TopLevel/BrnGameMainFlowController.h"
#include "GameSource/Game/BrnGameModule.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameFlowController/TopLevel/BrnGameMainFlowController.cpp"
// ARTIST823AACF8: use the controller embedded in the live main-game object.
void MainGameFlowStateInGame::OnEnter()
{
    gpBurnoutGame->GetMainFlowStateMachine().SetInGameState(true);
    gpBurnoutGame->RequestGuiFsmStage(5);
}

// ARTIST823AAD28.
void MainGameFlowStateInGame::OnLeave()
{
    gpBurnoutGame->GetMainFlowStateMachine().SetInGameState(false);
}

// ARTIST823E79B8.
void MainGameFlowStateInGame::Render()
{
    gpBurnoutGame->DoDispatch();
}

// ARTIST823F3048: DoUpdate owns the complete frame; then consume game-over.
void MainGameFlowStateInGame::Update()
{
    gpBurnoutGame->DoUpdate();
    if (!gpBurnoutGame->IsGameOverRequested())
        return;
    gpBurnoutGame->ClearGameOver();
    BrnGameMainFlowController::GameMainFlowController& lrController =
        gpBurnoutGame->GetMainFlowStateMachine();
    const BrnGameMainFlowController::EMainGameFlowState leState = lrController.GetCurrentState();
    if (leState < 0 || leState >= BrnGameMainFlowController::E_MGS_COUNT)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("meCurrentState >= 0 && meCurrentState < E_MGS_COUNT",
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 206));
        CgsDev::Assert::EndAssert();
    }
    switch (lrController.GetCurrentState())
    {
    case BrnGameMainFlowController::E_MGS_INITIAL_LOADING_SCREEN:
        break;
    case BrnGameMainFlowController::E_MGS_CHECK_DISK_SPACE:
        break;
    case BrnGameMainFlowController::E_MGS_MARKETING_SCREENS:
        break;
    case BrnGameMainFlowController::E_MGS_START_SCREEN:
        break;
    case BrnGameMainFlowController::E_MGS_MEMORY_CARD:
        break;
    case BrnGameMainFlowController::E_MGS_COMPLETE_LOADING:
        break;
    case BrnGameMainFlowController::E_MGS_IN_GAME:
        lrController.GetState(BrnGameMainFlowController::E_MGS_IN_GAME)->OnLeave();
        lrController.SetCurrentStateRaw(BrnGameMainFlowController::E_MGS_START_SCREEN);
        lrController.GetState(BrnGameMainFlowController::E_MGS_START_SCREEN)->OnEnter();
        break;
    default:
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("Unknown main game state.\n",
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 297));
        CgsDev::Assert::EndAssert();
        break;
    }
}

#undef CGS_ARTIST_FILE
