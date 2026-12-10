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

// X360 0x823545F0. Returns the first landmark on the route (maLandmarkIndices[0]). The X360
// build asserts the race has at least two landmarks before reading (BrnRace.h:144) -- the asm
// loads the half-word at +0x30 (maLandmarkIndices[0]) and writes it through the return buffer.
LandmarkIndex Race::GetStartLandmarkIndex() const
{
    CGS_ASSERT_AT(muNumLandmarks >= 2,
        "Need at least two landmarks for a race", CGS_ARTIST_BRNRACE_H_FILE, 144 /* ARTIST 0x82354620 */);

    return maLandmarkIndices[0];
}

// X360 0x824EA988. Returns the last landmark on the route (maLandmarkIndices[muNumLandmarks-1]).
// The X360 build asserts at least two landmarks (BrnRace.h:152) then loads the half-word at byte
// (muNumLandmarks + 0x17) * 2 == 0x30 + (muNumLandmarks - 1)*2 == &maLandmarkIndices[num-1].
LandmarkIndex Race::GetFinishLandmarkIndex() const
{
    CGS_ASSERT_AT(muNumLandmarks >= 2,
        "Need at least two landmarks for a race", CGS_ARTIST_BRNRACE_H_FILE, 152 /* ARTIST 0x824EA9B8 */);

    return maLandmarkIndices[muNumLandmarks - 1];
}

}
