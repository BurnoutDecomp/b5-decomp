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
    // The floats are DWARF :35..:62 in declaration order, ARTIST's .rdata run 0x82020EF8..0x82020F38 (most have no reader left).
    static const f32 KF_TEMP_PLAYER_LIST_SIZE         = 20.0f;         // :35, 0x82020EF8
    static const f32 KF_TEMP_PLAYER_LIST_ROW_GAP      = 4.0f;          // :36, 0x82020EFC
    static const f32 KF_TEMP_PLAYER_LIST_COLUMN_GAP   = 4.0f;          // :37, 0x82020F00
    static const f32 KF_TEMP_PLAYER_LIST_POS_X        = 50.0f;         // :41, 0x82020F04
    static const f32 KF_TEMP_PLAYER_LIST_POS_Y        = 300.0f;        // :42, 0x82020F08
    static const f32 KF_TEMP_PLAYER_TEAM_STATUS_SIZE  = 35.0f;         // :44, 0x82020F0C
    static const f32 KF_TEMP_PLAYER_TEAM_STATUS_POS_X = 420.0f;        // :45, 0x82020F10
    static const f32 KF_TEMP_PLAYER_TEAM_STATUS_POS_Y = 70.0f;         // :46, 0x82020F14
    static const f32 KF_TEMP_METRES_TO_FEET           = 3.28084f;      // :50, 0x82020F18 (4051F948)
    static const f32 KF_TEMP_METRES_TO_MILES          = 0.000621371204f;   // :51, 0x82020F1C (3A22E384)
    static const f32 KF_TEMP_LEADER_POS_X             = 50.0f;         // :53, 0x82020F20
    static const f32 KF_TEMP_LEADER_POS_Y             = 100.0f;        // :54, 0x82020F24
    static const f32 KF_TEMP_LEADER_SIZE              = 20.0f;         // :55, 0x82020F28
    static const f32 KF_TEMP_TIMER_SIZE               = 20.0f;         // :58, 0x82020F2C
    static const f32 KF_TEMP_LEADER_GAP               = 2.0f;          // :59, 0x82020F30
    static const f32 KF_TEMP_TIMER_POS_X              = 1030.0f;       // :61, 0x82020F34
    static const f32 KF_TEMP_TIMER_POS_Y              = 350.0f;        // :62, 0x82020F38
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

    // Force the current event to finish at the menu-selected finishing position.
    void ModeManagerDebugComponent::FinshMode(void* lpData)
    {
        static_cast<ModeManagerDebugComponent*>(lpData)->mpModeManager->FinishCurrentModeNextUpdateWithFinishPosition(
            static_cast<ModeManagerDebugComponent*>(lpData)->miFinishPosition);
    }
}
