#include "GameSource/GameState/ModeManager/GameModes/BrnOfflineGameMode.h"

#include "GameSource/GameState/ModeManager/BrnModeManager.h"
#include "GameSource/GameState/Progression/BrnProgressionManager.h"
#include "GameSource/GameState/BrnGameStateTypes.h"
#include "SharedClasses/Trigger/BrnTriggerData.h"
#include "SharedClasses/Trigger/BrnLandmark.h"
#include "SharedClasses/Maths/BrnVectorMaths.h"   // Vector3 operator-/Dot/Length/GetY (kept out of the generated vendor header)

namespace BrnGameState
{
// X360 0x82321E38, file BrnOfflineGameMode.cpp:27. The minimum world-Y a landmark may
// sit at relative to the search origin before it is rejected as a destination. The leading
// "HACK" matches the original symbol name -- it patches around landmarks authored below the
// drivable surface. -150.0 is the flt_820211E4 constant the X360 height test compares
// against (delta.y > KF_HACK_MIN_LANDMARK_HEIGHT).
const f32 KF_HACK_MIN_LANDMARK_HEIGHT = -150.0f;

// Above this squared distance the forced-debug landmark is accepted immediately; 100^2
// world units. X360: the flt_82005D9C compared against the squared delta in the debug
// "always race to one landmark" branch.
// KF_DEBUG_FORCE_MIN_DISTANCE_SQUARED: the literal 10000.0f at its uses (no DWARF name)

// X360 0x8232FE58, BrnOfflineGameMode.cpp:50. Forwards to the GameMode base (which stores
// the ModeManager* and zero-inits the shared mode flags), then marks this mode OFFLINE and
// seeds the debug "always race to a single landmark" overrides (disabled, design index 41).
// The Hex-Rays `int result`/`return result` are register-reuse artifacts of a void function and
// are dropped; the X360 body is four instructions after the base call:
//   li  r11, 0    / li  r10, 0x29
//   stb r11, 0xAC(r31)  -> *(this+172) = 0  -> mbIsOnline                        = false
//   stb r11, 0xB4(r31)  -> *(this+180) = 0  -> mbDebugAlwaysRaceToSingleLocation = false
//   stw r10, 0xB8(r31)  -> *(this+184) = 41 -> miDebugDesignIndexOfLandmarkToAlwaysRaceTo
//
// [!] NAME CORRECTED 2026-08-26 (wave-B fix round): +0xAC was transcribed as `mbConstructed`.
// It is mbIsOnline -- the SAME byte OnlineGameMode::Construct @0x8232FEB4 stores 1 into, and the
// one ModeManager::ProcessEvent @0x82340AF4 reads to choose the online vs offline stunt scorer.
// While it was misnamed, GameMode::IsOnline() returned a member nothing ever wrote.
void OfflineGameMode::Construct(ModeManager* lpModeManager)
{
    GameMode::Construct(lpModeManager);
    mbIsOnline = false;
    mbDebugAlwaysRaceToSingleLocation = false;
    miDebugDesignIndexOfLandmarkToAlwaysRaceTo = 41;
}

// X360 vtable slot 7 (vtbl+28), folded leaf 0x82C296C8 == `li r3,1; blr`, identical in all eight
// offline mode vtables. ModeManager::StartGameMode @0x8234FCE8 calls it directly and hands the
// result to the frame-rate manager. See the restoration note in BrnOfflineGameMode.h.
CgsSystem::EFrameRateManagerType OfflineGameMode::GetFrameRateType() const
{
    return CgsSystem::E_FRAMERATEMANAGER_MULTIPLE_CAPPED;
}

// X360 0x82321E38, BrnOfflineGameMode.cpp:98. Walks every landmark in the supplied
// TriggerData and collects those usable as a race destination from lv3Origin:
//   - the debug override short-circuits: when mbDebugAlwaysRaceToSingleLocation is set and a
//     landmark's design index matches the forced one, if it is far enough away
//     (squared distance > 100^2) it is selected on its own and the scan stops, returning 1;
//   - otherwise, when lbApplyDirectionFilter is set, landmarks lying behind the reference
//     direction lv3Direction (negative dot with the origin->landmark vector) are skipped;
//   - a landmark is accepted when its straight-line distance from the origin lies strictly
//     inside (lfMinDistance, lfMaxDistance) and its height above the origin clears
//     KF_HACK_MIN_LANDMARK_HEIGHT.
// Accepted landmarks have their region index (wrapped as a LandmarkIndex) and AI-section
// index appended to the two parallel output arrays. The de-optimised body restores the
// SIMD reciprocal-sqrt refinement to a plain Vector3 length, the inlined TriggerData::
// GetLandmark accessor (whose own bounds assert lives in its TU) to a call, and the
// magic-multiply ModeManager->ProgressionManager indirection to GetProgressionManager().
u32 OfflineGameMode::SelectRandomDestinations(const BrnTrigger::TriggerData* lpTriggerData,
                                              Vector3 lPlayerPos,
                                              Vector3 lStartDir,
                                              f32 lfMinDist,
                                              f32 lfMaxDist,
                                              LandmarkIndex* laLandmarkIndices,
                                              u16* luLandmarkAISections,
                                              bool lbDoDirectionCheck)
{
    // DWARF BrnOfflineGameMode.cpp:100 / :101.
    s32 liLandmarkIndex;
    u32 luNumLandmarksInRange = 0;

    for (liLandmarkIndex = 0; liLandmarkIndex < lpTriggerData->GetLandmarkCount(); ++liLandmarkIndex)
    {
        const BrnTrigger::Landmark* lpLandmark = lpTriggerData->GetLandmark(liLandmarkIndex);
        Vector3 lLandmarkPos      = lpLandmark->GetBoxRegion()->GetPosition();
        Vector3 lVectorToLandmark = lLandmarkPos - lPlayerPos;

        // Debug override: the one landmark with the chosen design index, unless it is within 100 m of the player.
        if (mbDebugAlwaysRaceToSingleLocation && lpLandmark->GetDesignIndex() == miDebugDesignIndexOfLandmarkToAlwaysRaceTo)
        {
            f32 lfDistFromBoatyardSquared = rw::math::vpu::MagnitudeSquared(lVectorToLandmark);   // DWARF :121
            if (lfDistFromBoatyardSquared > 10000.0f)   // 0x82005D9C
            {
                laLandmarkIndices[0]    = LandmarkIndex(lpLandmark->GetRegionIndex());
                luLandmarkAISections[0] = mpModeManager->GetProgressionManager()->FindLandmarkAISectionIndex(lpLandmark->GetId());
                return 1;
            }
        }

        if (!lbDoDirectionCheck || !(rw::math::vpu::Dot(lStartDir, lVectorToLandmark) < 0.0f))
        {
            f32 lfSeparation = rw::math::vpu::Magnitude(lVectorToLandmark);
            f32 lfLandmarkY  = lLandmarkPos.Y();   // the landmark's own height, 0x82322004

            if (lfSeparation > lfMinDist && lfSeparation < lfMaxDist && lfLandmarkY > KF_HACK_MIN_LANDMARK_HEIGHT)
            {
                laLandmarkIndices[luNumLandmarksInRange]    = LandmarkIndex(lpLandmark->GetRegionIndex());
                luLandmarkAISections[luNumLandmarksInRange] =
                    mpModeManager->GetProgressionManager()->FindLandmarkAISectionIndex(lpLandmark->GetId());
                ++luNumLandmarksInRange;
            }
        }
    }

    return luNumLandmarksInRange;
}
}
