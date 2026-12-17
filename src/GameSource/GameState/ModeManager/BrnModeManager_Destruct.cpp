#include "GameSource/GameState/ModeManager/BrnModeManager.h"

namespace BrnGameState
{
// ARTIST 0x823406E0. Both debug components' Destruct() are inlined here (stores through the component pointer, then the empty ICF-folded base teardown).
void ModeManager::Destruct()
{
    mScoringSystemDebugComponent.Destruct();
    mModeManagerDebugComponent.Destruct();
    mChallengeManager.Destruct();
    mHUDMessageLogic.Destruct();
    for (s32 i = 0; i < KI_GAME_MODE_SLOTS; ++i)
    {
        if (mapGameModes[i] != 0)
            mapGameModes[i]->Destruct();
    }
    mbReadyForModeIntro = false;
    mbIsModePrepared = false;
    mbFinishedOnlineEvent = false;
    mbFinishedOnlineLobbyMode = false;
    mbStuntChallengeActive = false;
}
}
