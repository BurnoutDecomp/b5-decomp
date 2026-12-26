#include "GameSource/GameState/ModeManager/Scoring/BrnPursuitModeScoring.h"

#include "GameSource/GameState/BrnGameActions.h"                       // ShutdownAction
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "rw/math/vpu/vector3_operation.h"

// The pursuit scorer. ARTIST links none of these functions (the mode has no caller left), but its .rdata holds the file's two
// constants (0x82020FA4 and 0x82021128), so the unit still compiles it. The bodies come from the PS3 build (DWARF
// BrnPursuitModeScoring.cpp:50..:245 and its line table).

#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/Scoring/BrnPursuitModeScoring.cpp"

namespace BrnGameState
{
    // DWARF :31. 0x82020FA4: the word fills the gap before the 8-byte aligned vehicle score table.
    static const f32 KF_MAX_SEPARATION_FOR_PURSUIT_MODE = 1000.0f;
    // DWARF :32. 0x82021128, after the table.
    static const f32 KF_SEPARATION_FOR_PURSUIT_WARNING  = 600.0f;

    // DWARF :50.
    void PursuitModeScoring::Construct()
    {
        ClearData();
    }

    // DWARF :67.
    bool PursuitModeScoring::Prepare(s32 liRivalCarTotalDamage, EGlobalRaceCarIndex lePursuedCarIndex)
    {
        CGS_ASSERT_AT(lePursuedCarIndex != E_GLOBAL_RACE_CAR_INDEX_INVALID, "lePursuedCarIndex != E_GLOBAL_RACE_CAR_INDEX_INVALID",
                      CGS_ARTIST_FILE, 69);

        ClearData();
        mePursuedCarIndex = lePursuedCarIndex;
        mbGameModeActive  = true;
        miRivalCarDamage  = liRivalCarTotalDamage;

        return true;
    }

    // DWARF :98.
    void PursuitModeScoring::Update(const BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface* lpGlobalRaceCarInterface,
                                    f32 lfTimeStep)
    {
        EGlobalRaceCarIndex lePlayerGlobalRaceCarIndex;
        Vector3 lPlayerPos;
        Vector3 lRivalPos;
        Vector3 lDiff;

        if (mbGameModeActive)
        {
            CGS_ASSERT_AT(lpGlobalRaceCarInterface != NULL, "lpGlobalRaceCarInterface != NULL", CGS_ARTIST_FILE, 110);
            CGS_ASSERT_AT(mePursuedCarIndex != E_GLOBAL_RACE_CAR_INDEX_INVALID, "mePursuedCarIndex != E_GLOBAL_RACE_CAR_INDEX_INVALID",
                          CGS_ARTIST_FILE, 111);

            lePlayerGlobalRaceCarIndex = lpGlobalRaceCarInterface->GetPlayerGlobalRaceCarIndex();
            lPlayerPos = lpGlobalRaceCarInterface->GetRaceCarPosition(lePlayerGlobalRaceCarIndex);
            lRivalPos  = lpGlobalRaceCarInterface->GetRaceCarPosition(mePursuedCarIndex);
            lDiff = lRivalPos - lPlayerPos;
            mfSeparationFromRival = rw::math::vpu::Magnitude(lDiff);

            if (mfSeparationFromRival > KF_MAX_SEPARATION_FOR_PURSUIT_MODE)
            {
                mfTimeOutOfRange += lfTimeStep;
            }
            else if (mfSeparationFromRival > KF_SEPARATION_FOR_PURSUIT_WARNING)
            {
                if (!mbNeedToDoLosingYouMessage)
                {
                    mbNeedToDoLosingYouMessage = true;
                }
                mfTimeOutOfRange = 0.0f;
            }
            else
            {
                mbNeedToDoLosingYouMessage = false;
                mfTimeOutOfRange = 0.0f;
            }
        }
    }

    // DWARF :155.
    bool PursuitModeScoring::Release()
    {
        mbGameModeActive = false;
        return true;
    }

    // DWARF :172.
    void PursuitModeScoring::Destruct()
    {
    }

    // DWARF :187.
    void PursuitModeScoring::ClearData()
    {
        mePursuedCarIndex          = E_GLOBAL_RACE_CAR_INDEX_INVALID;
        mfSeparationFromRival      = 0.0f;
        mfTimeOutOfRange           = 0.0f;
        miRivalCarDamage           = 0;
        mbGameModeActive           = false;
        mbNeedToDoLosingYouMessage = false;
    }

    // DWARF :208.
    void PursuitModeScoring::OnPlayerDoesATakedown(ScoringSystem* lpScoringSystem, CgsSystem::Time lCurrentTime,
                                                   GameStateModuleIO::GameActionQueue* lpOutputActionQueue)
    {
        if (mbGameModeActive)
        {
            miRivalCarDamage--;
            if (miRivalCarDamage < 0)
            {
                miRivalCarDamage = 0;
            }

            if (miRivalCarDamage <= 0)
            {
                GameStateModuleIO::ShutdownAction lShutdownAction;
                lpOutputActionQueue->AddGameAction(lShutdownAction);
            }
        }
    }

    // DWARF :245.
    void PursuitModeScoring::OnPlayerHitsRival(BrnPhysics::Vehicle::EImpactType leImpactType)
    {
    }
}

#undef CGS_ARTIST_FILE
