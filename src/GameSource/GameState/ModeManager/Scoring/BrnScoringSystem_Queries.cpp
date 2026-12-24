// ============================================================================
// b5-decomp/src/GameSource/GameState/ModeManager/Scoring/BrnScoringSystem_Queries.cpp
// ============================================================================
// Out-of-line bodies of the ScoringSystem per-car queries that DWARF homes in BrnScoringSystem.cpp
// (GetRaceCarTotalTime :707, GetRaceCarFastestLapTime :721). The ten queries whose asserts name
// BrnScoringSystem.h (lines 1968..2387) are header-inline and live in BrnScoringSystem.h.

#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"

#define CGS_ARTIST_FILE_BRNSCORINGSYSTEM_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/Scoring/BrnScoringSystem.cpp"

namespace BrnGameState
{
    // ------------------------------------------------------------------------
    // GetRaceCarTotalTime  --  X360 0x8231F480  (DWARF :707)
    // Returns the car's total elapsed time.  When the car has completed at least
    // the full lap count, this is the sum of its per-lap times
    // (CarScoreData::maaLapTimes[0 .. completedLaps)).  Otherwise, if the mode
    // timer was never started (mStartTime seconds < 0) the car's recorded finish
    // time is returned; if it is running, the live elapsed time (lTime - start)
    // is returned.  Returns Time(0) when no record matches the index.
    // ------------------------------------------------------------------------
    const CgsSystem::Time ScoringSystem::GetRaceCarTotalTime(EActiveRaceCarIndex leRaceCarIndex,
                                                             const CgsSystem::Time& lTime) const
    {
        CGS_ASSERT_AT((leRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) &&
                   (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) && "
                   "(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_FILE_BRNSCORINGSYSTEM_CPP, 828);

        const CarData*                         lpCarData;
        const GameStateModuleIO::CarScoreData* lpCarScore;
        CgsSystem::Time                        lTotalTime(0.0f);
        u32                                    luLapIndex;

        lpCarData = GetCarData(leRaceCarIndex);
        if (lpCarData != NULL)
        {
            lpCarScore = lpCarData->GetScoreData();

            if (lpCarScore->muCompletedLaps < muTotalLaps)
            {
                // Still racing: the elapsed time, or the recorded one when the timer never started.
                if (mStartTime.GetSeconds() >= 0)
                {
                    return lTime - mStartTime;
                }
                return lpCarScore->mTotalTime;
            }

            for (luLapIndex = 0; luLapIndex < lpCarScore->muCompletedLaps; ++luLapIndex)
            {
                lTotalTime += lpCarScore->maaLapTimes[luLapIndex];
            }
        }

        return lTotalTime;
    }

    // ------------------------------------------------------------------------
    // GetRaceCarFastestLapTime  --  X360 0x8231F880  (DWARF :721)
    // Returns the car's fastest completed lap, scanning the per-lap times from
    // lap index 1 up to (but excluding) the completed-lap count
    // (CarScoreData::maaLapTimes[1 .. completedLaps)).  The running best starts
    // at Time(0) and is replaced on the first sample and whenever a strictly
    // smaller lap is found.  Returns Time(0) when no record matches the index or
    // when fewer than two laps have been completed.
    // ------------------------------------------------------------------------
    const CgsSystem::Time ScoringSystem::GetRaceCarFastestLapTime(EActiveRaceCarIndex leRaceCarIndex) const
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                   (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "( leActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID ) && "
                   "( leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT )", CGS_ARTIST_FILE_BRNSCORINGSYSTEM_CPP, 945);

        CgsSystem::Time                        lFastestTime;
        const CarData*                         lpCarData;
        const GameStateModuleIO::CarScoreData* lpCarScore;
        u32                                    luLapIndex;

        lFastestTime.SetFloatVal(0.0f);

        lpCarData = GetCarData(leRaceCarIndex);
        if (lpCarData != NULL)
        {
            lpCarScore = lpCarData->GetScoreData();

            // The first lap is left out (0x8231F904).
            for (luLapIndex = 1; luLapIndex < lpCarScore->muCompletedLaps; ++luLapIndex)
            {
                if (lFastestTime.GetFloatVal() == 0.0f || lpCarScore->maaLapTimes[luLapIndex] < lFastestTime)
                {
                    lFastestTime = lpCarScore->maaLapTimes[luLapIndex];
                }
            }
        }

        return lFastestTime;
    }

    // ------------------------------------------------------------------------------------
    // ScoringSystem::GetNewlyWreckedCarCount
    //
    // "Bodies land with the ScoringSystem TU; declare-only suffices for the `cl /c` compile
    // gate" -- that note (BrnScoringSystem.h:458) expires here: the compile gate is not the
    // gate any more, because AchievementManagerBase::OnBodyShop is now a LINK requirement of
    // the mounted drive-thru chain, and this is its only unresolved callee.
    //
    // The offsets the header calls "out of scope" ARE mapped now, and they are two ordinary
    // members of this class: X360 OnBodyShop @0x8235AA18 computes
    // `*(mpScoringSystem + 0x4B58) - *(mpScoringSystem + 0x4B5C)` and tests it == 1, and
    // 0x4B58 / 0x4B5C are miMaximumPlayerCrashedNumber / miCurrentPlayerCrashedNumber
    // (BrnScoringSystem.h:728/:729, DWARF :1213/:1214). So the count is the HIGH-WATER wreck
    // count minus the wrecks still outstanding -- i.e. how many of the player's wrecks have
    // been cleared, which is exactly "newly wrecked-but-not-yet-repaired" read from the other
    // end. No assert: the console has none and neither word is indexed.
    // ------------------------------------------------------------------------------------
    // (GetNewlyWreckedCarCount is defined in the class: see BrnScoringSystem.h.)
}

#undef CGS_ARTIST_FILE_BRNSCORINGSYSTEM_CPP
