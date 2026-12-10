#include "SharedClasses/Progression/BrnRace.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT (AddLandmark / landmark-index getters)

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnProgression::Race::Construct                @ 0x826767D8
//   BrnProgression::Race::AddLandmark              @ 0x82354660
//   BrnProgression::Race::GetStartLandmarkIndex    @ 0x823545F0
//   BrnProgression::Race::GetFinishLandmarkIndex   @ 0x824EA988

namespace BrnProgression
{

// X360 0x826767D8. Resets a Race to its default state. The X360 build inlines the BaseRace
// bring-up (empty name, default id, cleared flags/rank/laps) and then fills the landmark
// table with the invalid sentinel and zeroes the landmark count. The mauAiSectionIndices
// array is intentionally left untouched by Construct (it is populated by AddLandmark).
void Race::Construct()
{
    // ---- Inlined BaseRace bring-up (protected members reached through the base) ----------
    macName[0] = '\0';
    // ARTIST 0x826767EC-0x826767F8 clears the ID, rank, laps and flags in order.
    mId     = 0;
    muRank  = 0;
    muLaps  = 0;
    mxFlags = 0;

    // ---- Race-specific: clear every landmark slot to the invalid sentinel ----------------
    for (s32 liIndex = 0; liIndex < KI_MAX_LANDMARKS; ++liIndex)
    {
        // ARTIST 0x826767FC reads the LANDMARK sentinel (0xFFFF at 0x82F2C940).
        maLandmarkIndices[liIndex] = BrnGameState::K_INVALID_LANDMARK;
    }

    muNumLandmarks = 0;
}

// Race::GetStartLandmarkIndex (0x823545F0) and GetFinishLandmarkIndex (0x824EA988) are header-inline
// (DWARF BrnRace.h:144 / :152, no .cpp entry): their bodies live in BrnRace.h.

}
