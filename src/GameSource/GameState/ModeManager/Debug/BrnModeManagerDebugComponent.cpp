#include "GameSource/GameState/ModeManager/Debug/BrnModeManagerDebugComponent.h"
#include "GameSource/GameState/ModeManager/BrnModeManager.h"   // [stuntrace waveB] moved here out
                                                               // of the component header to break the
                                                               // embed cycle; this TU needs the real type.
#include "GameSource/GameState/ModeManager/Scoring/BrnStuntModeScoring.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"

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
    static const f32 KF_TEMP_TIMER_POS_X = 1030.0f;   // flt_82020F34
    static const f32 KF_TEMP_TIMER_POS_Y = 350.0f;    // flt_82021398
    static const Vector2 K_TEMP_TIMER_POS( KF_TEMP_TIMER_POS_X, KF_TEMP_TIMER_POS_Y );                 // :63
    static const Vector2 K_TEMP_TIMER_POS_TARGET( KF_TEMP_TIMER_POS_X, 370.0f );                       // :64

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
    void ModeManagerDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpRender)
    {
        static const f32 KF_X = 50.0f;
        static const f32 KF_TEXT_SCALE = 16.0f;
        // KU_TEXT_COLOUR retired (no DWARF name): its 5 use(s) spell rw::RGBA(255, 255, 255, 255), the immediate the u32 constant gave

        if (mbShowModeInfo)
        {
            CgsDev::SimpleStrStream lStream;
            const GameMode* lpCurrentMode = mpModeManager->mpCurrentGameMode;

            if (lpCurrentMode != 0)
            {
                lStream << lpCurrentMode->GetName() << " state: " << lpCurrentMode->GetCurrentState() << "\n";
                lpRender->DrawText(lStream.GetBuffer(), KF_X, 100.0f,
                              KF_TEXT_SCALE, rw::RGBA(255, 255, 255, 255));

                lStream.Reset();
                lStream << "Traffic level: " << mpModeManager->mCurrentGameModeParams.mfTrafficDensityScale;
                lpRender->DrawText(lStream.GetBuffer(), KF_X, 120.0f,
                              KF_TEXT_SCALE, rw::RGBA(255, 255, 255, 255));

                lStream.Reset();
                lStream << "Rank ratio: " << mpModeManager->mCurrentGameModeParams.mfProgressionRankAsRatio;
            }
            else
            {
                lStream << "No mode";
            }

            lpRender->DrawText(lStream.GetBuffer(), KF_X, 140.0f,
                          KF_TEXT_SCALE, rw::RGBA(255, 255, 255, 255));

            const GameStateModuleIO::EGameModeType leMode = mpModeManager->meCurrentGameModeType;
            bool lbDrawModeLine = false;
            lStream.Reset();

            if (leMode == GameStateModuleIO::E_MODE_ROAD_RAGE)
            {
                lStream << "Madness: " << mpModeManager->mRoadRage.GetRoadRageMadness()
                        << ", madness ratio: " << mpModeManager->mRoadRage.GetRoadRageMadnessRatio();
                lbDrawModeLine = true;
            }
            else if (leMode == GameStateModuleIO::E_MODE_MARKED_MAN)
            {
                lStream << "Opponent count: " << mpModeManager->mSurvivor.GetBroadcastOpponentCount()
                        << ", max ramp timer: " << mpModeManager->mSurvivor.GetMaxRampTimer()
                        << ", ramp timer: " << mpModeManager->mSurvivor.GetRampTimer();
                lbDrawModeLine = true;
            }
            else if (leMode == GameStateModuleIO::E_MODE_STUNT_ATTACK ||
                     leMode == GameStateModuleIO::E_MODE_ONLINE_FUGITIVE ||
                     leMode == GameStateModuleIO::E_MODE_ONLINE_FREE_BURN ||
                     leMode == GameStateModuleIO::E_MODE_ONLINE_MODE_END)
            {
                const StuntModeScoring* lpStuntScoring = mpModeManager->mScoringSystem.GetStuntScorer();
                lStream << "Combo time: " << lpStuntScoring->GetComboActiveTimer()
                        << ", billboards: " << lpStuntScoring->GetBillboardStuntCount();
                lbDrawModeLine = true;
            }

            if (lbDrawModeLine)
            {
                lpRender->DrawText(lStream.GetBuffer(), KF_X, 160.0f,
                              KF_TEXT_SCALE, rw::RGBA(255, 255, 255, 255));
            }

            if (leMode == GameStateModuleIO::E_MODE_ONLINE_FUGITIVE ||
                leMode == GameStateModuleIO::E_MODE_ONLINE_FREE_BURN ||
                leMode == GameStateModuleIO::E_MODE_ONLINE_MODE_END)
            {
                lStream.Reset();
                const u32 luCarCount = mpModeManager->mScoringSystem.GetNumberOfActiveCars();
                for (u32 luCar = 0; luCar < luCarCount; ++luCar)
                {
                    const CarData* lpCarData = mpModeManager->mScoringSystem.GetCarData(
                        static_cast<EActiveRaceCarIndex>(luCar));
                    if (lpCarData != 0)
                    {
                        lStream << lpCarData->GetScoreData()->GetOnlineStuntScore() << " ";
                    }
                }
                lpRender->DrawText(lStream.GetBuffer(), KF_X, 160.0f,
                              KF_TEXT_SCALE, rw::RGBA(255, 255, 255, 255));
            }
        }

        if (mbInfiniteLives)
        {
            mpModeManager->mScoringSystem.ResetRoadRageCrashesForPlayer();
        }
    }

    // Force the current event to finish at the menu-selected finishing position.
    void ModeManagerDebugComponent::FinshMode(void* lpData)
    {
        static_cast<ModeManagerDebugComponent*>(lpData)->mpModeManager->FinishCurrentModeNextUpdateWithFinishPosition(
            static_cast<ModeManagerDebugComponent*>(lpData)->miFinishPosition);
    }
}
