// ============================================================================
// b5-decomp/src/GameSource/GameState/AchievementManager/BrnGameStateAchievementManagerBase_Freeburn.cpp
// ============================================================================
// A SPLIT of AchievementManager/PS3/BrnGameStateAchievementManagerPS3.cpp, not a second copy:
// the two bodies below were MOVED out of that file (see the pointer comments left in their
// place), so there is no ODR fork and mounting both files together would still be legal.
// Same shape and the same reason as the sibling BrnGameStateAchievementManagerBase_DriveThru.cpp.
//
// WHY THE SPLIT EXISTS. The X360 build is what is mounted -- AchievementManager/X360/
// BrnGameStateAchievementManagerX360.cpp plus the platform-neutral base -- and the PS3 unit is
// NOT on the build list. But eight AchievementManagerBase gameplay hooks whose X360-attested
// bodies happen to live in the PS3 unit are only defined there, and two of them are on the
// freeburn-challenge path that the ChallengeManager mount lights up:
//     AchievementManagerBase::OnFreeburnChallengeComplete(u32)
//         <- ChallengeManagerDebugComponent::CompleteAllChallenges, and the challenge-complete
//            leg of the manager itself
//     AchievementManagerBase::OnFreeburnChallengeBlockComplete()
// Mounting the whole PS3 unit to get them would drag in its other six hooks; splitting these two
// out costs ZERO new unresolved externals, because each one reaches only the two protected
// virtuals (IsAchievementEarnt / AchievementEarnt) that the base already declares.
//
// ⭐ DELETE-WHEN the PS3 unit is either mounted whole or folded into the base TU: fold these two
// back and drop this file.
//
// Ids stay X360-SKU numbering, spelled the same way and for the same reason as the parent TU's
// anonymous-namespace block (the X360 numbers its achievements differently from the PS3 DWARF
// EAchievement enum, so a raw id cannot be spelled with a PS3 enumerator name).
// ----------------------------------------------------------------------------

#include "GameSource/GameState/AchievementManager/BrnGameStateAchievementManagerBase.h"

namespace BrnGameState
{

namespace
{
    // ---- X360-attested achievement id (raw integer from the X360 .text). ----
    // FLAG: X360-SKU numbering; intentionally NOT the PS3 EAchievement names/values.
    const EAchievement E_X360_ACHIEVEMENT_FREEBURN_BLOCK_COMPLETE = static_cast<EAchievement>(47); // OnFreeburnChallengeBlockComplete (0x2F)

}

// ARTIST .data at 0x82CDBDC4: three {achievement ID, completed challenge count} rows.
// The separate count at 0x82CDBDDC is read both before and during the 0x8235B2D8 loop.
struct FreeburnChallengeAchievementEntry
{
    EAchievement meAchievement;
    u32 muThreshold;
};

FreeburnChallengeAchievementEntry KAPFREEBURN_CHALLENGE_ACHIEVEMENTS[] =
{
    { static_cast<EAchievement>(44), 1 },   // 0x82CDBDC4 / 0x82CDBDC8
    { static_cast<EAchievement>(45), 25 },  // 0x82CDBDCC / 0x82CDBDD0
    { static_cast<EAchievement>(46), 250 }, // 0x82CDBDD4 / 0x82CDBDD8
};
u32 KU_FREEBURN_CHALLENGE_ACHIEVEMENT_COUNT = 3; // 0x82CDBDDC

// ----------------------------------------------------------------------------
// OnFreeburnChallengeBlockComplete  (X360 0x8235B370)
//   Fires the freeburn-challenge-block achievement (id 47) unconditionally, first
//   time only. DWARF names the parameter liNumPlayers; ARTIST's body overwrites r4
//   with the id and never reads it, the caller still passes the player count.
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnFreeburnChallengeBlockComplete(s32 liNumPlayers)
{
    if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_FREEBURN_BLOCK_COMPLETE))
    {
        AchievementEarnt(E_X360_ACHIEVEMENT_FREEBURN_BLOCK_COMPLETE);
    }
}

// ----------------------------------------------------------------------------
// OnFreeburnChallengeComplete (X360 0x8235B2D8).
// Compare the threshold as unsigned and re-read the table count after each callback.
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnFreeburnChallengeComplete(u32 luNumberComplete)
{
    // ARTIST maintains the loop index in r30 and the current row in r31 at 0x8235B354..0x8235B358.
    for (u32 luIndex = 0; luIndex < KU_FREEBURN_CHALLENGE_ACHIEVEMENT_COUNT; ++luIndex)
    {
        const FreeburnChallengeAchievementEntry& lrEntry = KAPFREEBURN_CHALLENGE_ACHIEVEMENTS[luIndex];
        if (!IsAchievementEarnt(lrEntry.meAchievement)
            && luNumberComplete >= lrEntry.muThreshold)
        {
            AchievementEarnt(lrEntry.meAchievement);
        }
    }
}

} // namespace BrnGameState
