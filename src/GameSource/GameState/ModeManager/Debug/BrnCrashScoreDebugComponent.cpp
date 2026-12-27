#include "GameSource/GameState/ModeManager/Debug/BrnCrashScoreDebugComponent.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/Debug/BrnCrashScoreDebugComponent.cpp"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"  // CgsDev::Debug2DImmediateRender, RGBA, Vector2
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                                       // CgsCore::SPrintf
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                                            // CGS_ASSERT
#include "GameSource/GameState/ModeManager/Scoring/BrnCrashModeScoringRecentCrash.h"           // BrnGameState::CrashModeScoring

// Reconstructed from BURNOUT_X360_ARTIST.XEX. The "Showtime score" crash-mode debug overlay.
// RenderHUD/Update assert the scoring object is wired, OnActivate registers the two bool tweakables,
// and DisplayScores formats six live crash-scoring stats and draws them down the right of the HUD via
// the debug 2D immediate renderer (the X360 inlines CrashModeScoring's getters to direct member reads;
// five map onto the closed accessor set, the sixth -- "Highest jump" / mfHighestJump @ +0x320 -- has
// no accessor in the DWARF, so it is read directly as a friend, exactly as the X360 binary does).

namespace BrnGameState
{
    // File-scope debug-HUD text colour (X360 dword_82CDB850, referenced only here). Packed RGBA8;
    // the image word is 0xFF14B414: the green of BrnGameStateDebugComponent's constant of the same name.
    static const CgsDev::RGBA KU_INFO_TEXT_COLOUR(20, 180, 20, 255);

    // The inlined owner construction at ScoringSystem::Construct @0x82337FE0 stores exactly the
    // scoring-owner pointer at component+0x0C and clears the local display byte at component+0x10.
    // The inlined console body has no additional stores into the DebugComponent base.
    void CrashScoreDebugComponent::Construct(CrashModeScoring* lpCrashScoring)
    {
        mpCrashScoring = lpCrashScoring;
        mbShowScoring = false;
    }

    // DecFIGS names this override at 0x1CC534 and returns "Gameplay". ARTIST has no separate named
    // CrashScore symbol; its CrashPlayDebugComponent::GetPath @0x82312480 is the matching literal-return
    // leaf, which corroborates the inherited path value.
    const char* CrashScoreDebugComponent::GetPath() const
    {
        return "Gameplay";
    }

    // @ 0x82312168 - assert the scoring object is wired (the base Update has nothing else to do here).
    void CrashScoreDebugComponent::Update()
    {
        CGS_ASSERT_AT(mpCrashScoring != 0,
            "mpCrashScoring != NULL", CGS_ARTIST_FILE, 100 /* ARTIST 0x82312188 */);

    }

    // @ 0x823121B0
    const char* CrashScoreDebugComponent::GetName() const
    {
        return "Showtime score";
    }

    // @ 0x823121C0 - register the two crash-score debug tweakables with the debug menu: the local
    // "Display score" flag (this+0x10) and the scoring object's "Infinite Crash Mode" flag.
    void CrashScoreDebugComponent::OnActivate()
    {
        RegisterVariable(&mbShowScoring, "Display score");
        RegisterVariable(&mpCrashScoring->mbInfiniteCrashMode, "Infinite Crash Mode (never ends)");
    }

    // @ 0x82312210 - format and draw the six live crash-scoring stats down the HUD. x is fixed at
    // 190; y steps 120/150/170/190/210/230; the first line is drawn at scale 30, the rest at 20.
    void CrashScoreDebugComponent::DisplayScores(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        // DWARF BrnCrashScoreDebugComponent.cpp:157..:165; the positions are 190 (0x82022E60) and 120, 150, 170, 190, 210, 230.
        const f32 KF_LARGE_TEXT_SIZE = 30.0f;   // 0x82022E4C
        static const f32 KF_SMALL_TEXT_SIZE = 20.0f;   // 0x82022E34, loaded again at each use (0x823122F0, 0x82312330, ..)
        f32       lfTextXPos = 190.0f;
        f32       lfTextYPos = 120.0f;
        Vector2   lTextPos;
        char      lacBuff[64];

        lTextPos.Set(lfTextXPos, lfTextYPos);
        CgsCore::SPrintf(lacBuff, sizeof(lacBuff), "Distance = %dm", static_cast<s32>(mpCrashScoring->GetDistanceTravelled()));
        lpDisplay->DrawText(lacBuff, lTextPos, KF_LARGE_TEXT_SIZE, KU_INFO_TEXT_COLOUR, false);

        lfTextYPos += 30.0f;
        lTextPos.Set(lfTextXPos, lfTextYPos);
        CgsCore::SPrintf(lacBuff, sizeof(lacBuff), "Cars leaped = %d", mpCrashScoring->GetNumCarsLeapt());
        lpDisplay->DrawText(lacBuff, lTextPos, KF_SMALL_TEXT_SIZE, KU_INFO_TEXT_COLOUR, false);

        lfTextYPos += 20.0f;
        lTextPos.Set(lfTextXPos, lfTextYPos);
        CgsCore::SPrintf(lacBuff, sizeof(lacBuff), "Current combo count = %d", mpCrashScoring->GetCurrentComboCount());
        lpDisplay->DrawText(lacBuff, lTextPos, KF_SMALL_TEXT_SIZE, KU_INFO_TEXT_COLOUR, false);

        lfTextYPos += 20.0f;
        lTextPos.Set(lfTextXPos, lfTextYPos);
        CgsCore::SPrintf(lacBuff, sizeof(lacBuff), "Score multiplier = %d", mpCrashScoring->GetScoreMultiplier());
        lpDisplay->DrawText(lacBuff, lTextPos, KF_SMALL_TEXT_SIZE, KU_INFO_TEXT_COLOUR, false);

        lfTextYPos += 20.0f;
        lTextPos.Set(lfTextXPos, lfTextYPos);
        CgsCore::SPrintf(lacBuff, sizeof(lacBuff), "Longest air time = %.0f seconds", mpCrashScoring->GetBestAirTime());
        lpDisplay->DrawText(lacBuff, lTextPos, KF_SMALL_TEXT_SIZE, KU_INFO_TEXT_COLOUR, false);

        lfTextYPos += 20.0f;
        lTextPos.Set(lfTextXPos, lfTextYPos);
        // No accessor exists for the highest jump; the component is a friend.
        CgsCore::SPrintf(lacBuff, sizeof(lacBuff), "Highest jump = %.0f metres", mpCrashScoring->mfHighestJump);
        lpDisplay->DrawText(lacBuff, lTextPos, KF_SMALL_TEXT_SIZE, KU_INFO_TEXT_COLOUR, false);
    }

    // @ 0x8231EB90 - assert the scoring object is wired, then draw the readout if "Display score" is on.
    void CrashScoreDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpRender)
    {
        CGS_ASSERT_AT(mpCrashScoring != 0,
            "mpCrashScoring != NULL", CGS_ARTIST_FILE, 82 /* ARTIST 0x8231EBC0 */);
        if (mbShowScoring)
            DisplayScores(lpRender);
    }
}

#undef CGS_ARTIST_FILE
