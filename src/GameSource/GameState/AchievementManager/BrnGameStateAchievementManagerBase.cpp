// ============================================================================
// b5-decomp/src/GameSource/GameState/AchievementManager/BrnGameStateAchievementManagerBase.cpp
// ============================================================================
// Reconstruction of the platform-neutral achievement-tracking base
// (BrnGameState::AchievementManagerBase). The 15 X360-attested bodies owned by
// this TU watch gameplay events and, for each, fire the achievement through the
// two protected virtuals when its threshold is first met:
//
//   IsAchievementEarnt(id)  == X360 vtable slot 1 ( (*(*this + 4))(this, id) )
//   AchievementEarnt(id)    == X360 vtable slot 0 ( (**this)(this, id)       )
//
// The achievement ids are referenced through the X360-asm-attested
// E_X360_ACHIEVEMENT_* constants below: the X360 SKU numbers its achievements
// DIFFERENTLY from the PS3 DWARF EAchievement enum (e.g. OnFlatSpin fires id 9,
// where the PS3 enum names id 9 "5X_MULTIPLIER_IN_SHOWTIME"), so the raw ids the
// X360 passes cannot be spelled with the PS3 enumerator names. These constants
// keep every id a NAMED value (no bare integer literals in the bodies) while
// preserving the X360-attested numbering. They are file-local to this TU.
// ----------------------------------------------------------------------------
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/AchievementManager/BrnGameStateAchievementManagerBase.cpp"
#include "GameSource/GameState/AchievementManager/BrnGameStateAchievementManagerBase.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

#include "GameSource/GameState/Progression/BrnProgressionManager.h" // mpProgressionManager accessors
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h" // mpScoringSystem accessors / takedown query
#include "GameSource/GameState/BrnGameStateModule.h"                 // mpGameStateModule accessors
#include "GameSource/BurnoutConstants.h"                             // EActiveRaceCarIndex

namespace BrnGameState
{

namespace
{
    // ---- X360-attested achievement ids (raw integers from the X360 .text). ----
    // FLAG: X360-SKU numbering; intentionally NOT the PS3 EAchievement names/values.
    const EAchievement E_X360_ACHIEVEMENT_REPAIR_FIRST_WRECKED_CAR = static_cast<EAchievement>(0);  // OnBodyShop
    const EAchievement E_X360_ACHIEVEMENT_ROAD_RULE_TIME_WATT_ST   = static_cast<EAchievement>(1);  // OnSetRoadRule (TIME)
    const EAchievement E_X360_ACHIEVEMENT_ROAD_RULE_CRASH_CRAWFORD = static_cast<EAchievement>(2);  // OnSetRoadRule (CRASH)
    const EAchievement E_X360_ACHIEVEMENT_WIN_FIRST_RACE           = static_cast<EAchievement>(3);  // OnEventWin RACE
    const EAchievement E_X360_ACHIEVEMENT_COLLECT_5_STUNTS         = static_cast<EAchievement>(4);  // OnCollectStunt BILLBOARD
    const EAchievement E_X360_ACHIEVEMENT_COLLECT_25_SMASHES       = static_cast<EAchievement>(5);  // OnCollectStunt SMASH
    const EAchievement E_X360_ACHIEVEMENT_PERFECT_ROAD_RAGE        = static_cast<EAchievement>(7);  // OnTakedown
    const EAchievement E_X360_ACHIEVEMENT_SHUTDOWN_ROADRAGE_VAN    = static_cast<EAchievement>(8);  // OnBodyShop
    const EAchievement E_X360_ACHIEVEMENT_FLATSPIN                 = static_cast<EAchievement>(9);  // OnFlatSpin
    const EAchievement E_X360_ACHIEVEMENT_COLLECT_5_JUMPS          = static_cast<EAchievement>(11); // OnCollectStunt JUMP
    const EAchievement E_X360_ACHIEVEMENT_WIN_MARKED_MAN_NO_TAKEDOWN= static_cast<EAchievement>(12); // OnEventWin MARKED_MAN
    const EAchievement E_X360_ACHIEVEMENT_POWER_PARK               = static_cast<EAchievement>(16); // OnPowerParking
    const EAchievement E_X360_ACHIEVEMENT_BARREL_ROLL              = static_cast<EAchievement>(17); // OnBarrelRoll
    const EAchievement E_X360_ACHIEVEMENT_MILLIONAIRES_CLUB        = static_cast<EAchievement>(20); // OnEventWin STUNT_ATTACK
    const EAchievement E_X360_ACHIEVEMENT_WIN_10_XS_CARS           = static_cast<EAchievement>(21); // OnEventWin MARKED_MAN (>=25)
    const EAchievement E_X360_ACHIEVEMENT_GET_500_TAKEDOWNS        = static_cast<EAchievement>(22); // OnTakedown
    const EAchievement E_X360_ACHIEVEMENT_WIN_25_XS_CARS           = static_cast<EAchievement>(24); // OnEventWin MARKED_MAN (>=35)
    const EAchievement E_X360_ACHIEVEMENT_FIND_ALL_CARPARKS        = static_cast<EAchievement>(26); // OnFindAllCarParks
    const EAchievement E_X360_ACHIEVEMENT_COLLECT_ALL_BILLBOARDS   = static_cast<EAchievement>(27); // OnCollectAllStunts BILLBOARD
    const EAchievement E_X360_ACHIEVEMENT_COLLECT_ALL_SMASHES      = static_cast<EAchievement>(28); // OnCollectAllStunts SMASH
    const EAchievement E_X360_ACHIEVEMENT_COLLECT_ALL_JUMPS        = static_cast<EAchievement>(29); // OnCollectAllStunts JUMP
    const EAchievement E_X360_ACHIEVEMENT_SET_ALL_ROAD_RULE_TIME   = static_cast<EAchievement>(30); // OnSetAllRoadRules (TIME)
    const EAchievement E_X360_ACHIEVEMENT_SET_ALL_ROAD_RULE_CRASH  = static_cast<EAchievement>(31); // OnSetAllRoadRules (CRASH)
    const EAchievement E_X360_ACHIEVEMENT_FIND_ALL_DRIVE_THRUS     = static_cast<EAchievement>(32); // OnFindAllDriveThrus
    const EAchievement E_X360_ACHIEVEMENT_COMPLETE_GAME            = static_cast<EAchievement>(34); // OnGameCompletion
    // Console id 0xE, read straight off the inlined OnTakedownChain expansion in
    // GameStateModule::ProcessTakedownEvents. Deliberately NOT spelled with a declaration-record
    // enumerator name: the console SKU's numbering differs from that record in this band.
    const EAchievement E_CONSOLE_ACHIEVEMENT_TAKEDOWN_CHAIN        = static_cast<EAchievement>(14); // OnTakedownChain
    // Console id 0xD, read straight off the inlined OnShowTimeMultiplier expansion at the tail of
    // GameStateModule::UpdateShowtimeMode (`li r4, 0xD` @0x82381134 and @0x82381168). The PS3 base
    // body (DecFIGS 0x23F824) fires 21 == E_ACHIEVEMENT_10X_MULTIPLIER_IN_SHOW_TIME for the same
    // test; same achievement, console numbering -- so, like the one above, not spelled with the
    // declaration-record name.
    const EAchievement E_CONSOLE_ACHIEVEMENT_SHOWTIME_MULTIPLIER   = static_cast<EAchievement>(13); // OnShowTimeMultiplier
    // Console id 0x12, `li r4, 0x12` @0x8238F844: the same band of differing numbers.
    const EAchievement E_CONSOLE_ACHIEVEMENT_BOOST_CHAIN           = static_cast<EAchievement>(18); // OnBoostChain

    // OnSetRoadRule street ids (X360 64-bit CgsID literals).
    const CgsID KU_ROAD_ID_TIME_WATT_ST   = 0x5E2C9u;   // 385737  (score type TIME / 0)
    const CgsID KU_ROAD_ID_CRASH_CRAWFORD = 0x61121u;   // 397601  (score type CRASH / 1)

    // Thresholds (X360-attested compare immediates).
    const s32 KI_BARREL_ROLLS_FOR_ACHIEVEMENT  = 2;
    const f32 KF_FLATSPIN_DEGREES              = 360.0f;
    const s32 KI_POWER_PARK_CARS               = 100;
    const s32 KI_COLLECT_25                    = 25;
    const s32 KI_COLLECT_5                     = 5;
    const s32 KI_MARKED_MAN_WINS_FOR_10_CARS   = 25;
    const s32 KI_MARKED_MAN_WINS_FOR_25_CARS   = 35;
    const s32 KI_MILLIONAIRE_SCORE             = 1000000;
    const s32 KI_PERFECT_RAGE_TAKEDOWNS        = 10;
    const s32 KI_GET_500_TAKEDOWNS             = 500;
    const s32 KI_TAKEDOWN_CHAIN_FOR_ACHIEVEMENT = 10;   // OnTakedownChain (cmpwi chain, 0xA)
    const s32 KI_BOOST_CHAIN_FOR_ACHIEVEMENT   = 20;    // OnBoostChain (cmpwi r28, 0x14 @0x8238F868)
    const s32 KI_SHOWTIME_MULTIPLIER_FOR_ACHIEVEMENT = 10;   // OnShowTimeMultiplier (cmpwi r29, 0xA ; blt @0x8238115C)
}

// ----------------------------------------------------------------------------
// Construct  (X360 0x8235A948)
//   Stores the four manager back-pointers, each guarded non-null.
// ----------------------------------------------------------------------------
void AchievementManagerBase::Construct(BrnProgression::ProgressionManager* lpProgressionManager,
                                       StreetManager* lpStreetManager,
                                       ScoringSystem* lpScoringSystem,
                                       GameStateModule* lpGameStateModule)
{
    CGS_ASSERT_AT(lpProgressionManager,
        "lpProgressionManager", CGS_ARTIST_FILE, 64 /* ARTIST 0x8235A980 */);
    mpProgressionManager = lpProgressionManager;

    CGS_ASSERT_AT(lpStreetManager,
        "lpStreetManager", CGS_ARTIST_FILE, 67 /* ARTIST 0x8235A9A8 */);
    mpStreetManager = lpStreetManager;

    CGS_ASSERT_AT(lpScoringSystem,
        "lpScoringSystem", CGS_ARTIST_FILE, 70 /* ARTIST 0x8235A9D0 */);
    mpScoringSystem = lpScoringSystem;

    CGS_ASSERT_AT(lpGameStateModule,
        "lpGameStateModule", CGS_ARTIST_FILE, 73 /* ARTIST 0x8235A9F8 */);
    mpGameStateModule = lpGameStateModule;
}

// ----------------------------------------------------------------------------
// OnBodyShop  (X360 0x8235AA18)  -- MOVED, not deleted.
//   Its body now lives in the sibling BrnGameStateAchievementManagerBase_DriveThru.cpp,
//   together with OnFindAllDriveThrus / OnFindAllCarParks / OnFindAllEvents, because the
//   mounted drive-thru chain link-requires those four while this TU as a whole still cannot
//   be mounted (six of its other hooks' ScoringSystem / ProgressionManager callees are
//   bodiless -- see that file's banner and the note in tools/build/build_game_exe.bat).
//   ⭐ DELETE-WHEN those land: fold the split file back in here.
// ----------------------------------------------------------------------------

// ----------------------------------------------------------------------------
// OnSetRoadRule  (X360 0x8235AC08)
//   On setting a TIME road rule on Watt St, or a CRASH road rule on East
//   Crawford Drive, fire the matching achievement.
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnSetRoadRule(BrnStreetData::ScoreType leScoreType, CgsID lRoadId)
{
    switch (leScoreType)
    {
    case BrnStreetData::E_SCORE_TYPE_TIME:
        if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_ROAD_RULE_TIME_WATT_ST)
            && lRoadId == KU_ROAD_ID_TIME_WATT_ST)
        {
            AchievementEarnt(E_X360_ACHIEVEMENT_ROAD_RULE_TIME_WATT_ST);
        }
        break;

    case BrnStreetData::E_SCORE_TYPE_CRASH:
        if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_ROAD_RULE_CRASH_CRAWFORD)
            && lRoadId == KU_ROAD_ID_CRASH_CRAWFORD)
        {
            AchievementEarnt(E_X360_ACHIEVEMENT_ROAD_RULE_CRASH_CRAWFORD);
        }
        break;

    default:
        CGS_FAIL_AT("dodgy road rule type!", CGS_ARTIST_FILE, 252);
        break;
    }
}

// OnSetAllRoadRules moved to BrnGameStateAchievementManagerBase_RoadRules.cpp so
// the live Street Manager debug component can mount this exact leaf without
// pulling the unrelated achievement-event handlers in this large TU.

// ----------------------------------------------------------------------------
// OnTakedown  (X360 0x8235AAE0)
//   - GET_500_TAKEDOWNS: lifetime profile takedown tally >= 500.
//   - PERFECT_ROAD_RAGE: in ROAD_RAGE, the player has >= 10 mode takedowns and
//     zero mode crashes.
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnTakedown()
{
    const BrnProgression::Profile* lpProfile;
    CGS_ASSERT_AT(mpProgressionManager, "mpProgressionManager", CGS_ARTIST_FILE, 186);
    lpProfile = mpProgressionManager->GetProfile();
    CGS_ASSERT_AT(lpProfile, "lpProfile", CGS_ARTIST_FILE, 188);

    if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_GET_500_TAKEDOWNS)
        && lpProfile->GetTotalTakedownCount() >= KI_GET_500_TAKEDOWNS)
    {
        AchievementEarnt(E_X360_ACHIEVEMENT_GET_500_TAKEDOWNS);
    }

    if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_PERFECT_ROAD_RAGE)
        && mpGameStateModule->GetCurrentGameModeType() == GameStateModuleIO::E_MODE_ROAD_RAGE
        && mpScoringSystem->GetRoadRageScoring()->GetNumTakedownsAchieved() >= KI_PERFECT_RAGE_TAKEDOWNS
        && mpScoringSystem->GetRoadRagePlayerCrashes() == 0)
    {
        AchievementEarnt(E_X360_ACHIEVEMENT_PERFECT_ROAD_RAGE);
    }
}

// ----------------------------------------------------------------------------
// OnEventWin  (X360 0x82372978)
//   Dispatch on the won mode type. RACE win, MARKED_MAN car-challenge wins,
//   STUNT_ATTACK millionaire, and FACE_OFF win-without-takedown-against checks.
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnEventWin(GameStateModuleIO::EGameModeType leModeType)
{
    switch (leModeType)
    {
    case GameStateModuleIO::E_MODE_OFFLINE_RACE:
        if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_WIN_FIRST_RACE))
        {
            AchievementEarnt(E_X360_ACHIEVEMENT_WIN_FIRST_RACE);
        }
        break;

    case GameStateModuleIO::E_MODE_MARKED_MAN:
        // X360 case 8: win marked-man with zero takedowns against the player.
        if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_WIN_MARKED_MAN_NO_TAKEDOWN))
        {
            if (mpScoringSystem->GetNumberOfTakedownsAgainst(mpGameStateModule->GetPlayerActiveRaceCarIndex()) == 0)
            {
                AchievementEarnt(E_X360_ACHIEVEMENT_WIN_MARKED_MAN_NO_TAKEDOWN);
            }
        }
        break;

    case GameStateModuleIO::E_MODE_STUNT_ATTACK:
        // X360 case 7: millionaires-club -- player score >= 1,000,000 (online or offline block).
        if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_MILLIONAIRES_CLUB))
        {
            CGS_ASSERT_AT(mpScoringSystem, "mpScoringSystem", CGS_ARTIST_FILE, 356);
            CGS_ASSERT_AT(mpGameStateModule, "mpGameStateModule", CGS_ARTIST_FILE, 357);

            if (mpScoringSystem->GetStuntScorer(mpGameStateModule->IsOnlineGameMode())->GetCurrentScore() >= KI_MILLIONAIRE_SCORE)
            {
                AchievementEarnt(E_X360_ACHIEVEMENT_MILLIONAIRES_CLUB);
            }
        }
        break;

    case GameStateModuleIO::E_MODE_BURNING_ROUTE:
        // X360 case 5: car-challenge wins drive the win-10 / win-25 XS-car achievements.
        if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_WIN_10_XS_CARS)
            && mpProgressionManager->GetCarChallengeWinCount() >= KI_MARKED_MAN_WINS_FOR_10_CARS)
        {
            AchievementEarnt(E_X360_ACHIEVEMENT_WIN_10_XS_CARS);
        }
        if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_WIN_25_XS_CARS)
            && mpProgressionManager->GetCarChallengeWinCount() >= KI_MARKED_MAN_WINS_FOR_25_CARS)
        {
            AchievementEarnt(E_X360_ACHIEVEMENT_WIN_25_XS_CARS);
        }
        break;

    case GameStateModuleIO::E_MODE_ROAD_RAGE:
        // (X360 case 3 falls straight through to the function exit -- no achievement.)
        break;

    default:
        CGS_FAIL_AT(" invalid game mode type ", CGS_ARTIST_FILE, 390);
        break;
    }
}

// ----------------------------------------------------------------------------
// OnLicenseUpgrade  (X360 0x8235ADC8)
//   Map the new license rank (1..6) to its achievement via KAE_LICENSE_ACHIEVEMENTS
//   and fire it the first time.
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnLicenseUpgrade(u8 liNewLicenseRank)
{
    CGS_ASSERT_AT(liNewLicenseRank > 0 && liNewLicenseRank <= 6,
               "liNewLicenseRank > 0 && liNewLicenseRank <= 6", CGS_ARTIST_FILE, 408);

    // No local: ARTIST re-reads the table entry for each call (lwz r4, -4(r31) at 0x8235AE30 / 0x8235AE50).
    if (!IsAchievementEarnt(KAE_LICENSE_ACHIEVEMENTS[liNewLicenseRank - 1]))
    {
        AchievementEarnt(KAE_LICENSE_ACHIEVEMENTS[liNewLicenseRank - 1]);
    }
}

// ----------------------------------------------------------------------------
// OnCollectStunt  (X360 0x82366EB8)
//   Per-stunt-type collected-element counts cross their thresholds:
//     JUMP     -> COLLECT_5_JUMPS    when count >= 5
//     SMASH    -> COLLECT_25_SMASHES when count >= 25
//     BILLBOARD-> COLLECT_5_STUNTS   when count >= 5
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnCollectStunt(StuntElementType leStuntType)
{
    const s32 liCount = mpProgressionManager->GetCollectedStuntElementCount(leStuntType);

    switch (leStuntType)
    {
    case E_STUNT_ELEMENT_TYPE_JUMP:
        if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_COLLECT_5_JUMPS) && liCount >= KI_COLLECT_5)
        {
            AchievementEarnt(E_X360_ACHIEVEMENT_COLLECT_5_JUMPS);
        }
        break;

    case E_STUNT_ELEMENT_TYPE_SMASH:
        if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_COLLECT_25_SMASHES) && liCount >= KI_COLLECT_25)
        {
            AchievementEarnt(E_X360_ACHIEVEMENT_COLLECT_25_SMASHES);
        }
        break;

    case E_STUNT_ELEMENT_TYPE_BILLBOARD:
        if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_COLLECT_5_STUNTS) && liCount >= KI_COLLECT_5)
        {
            AchievementEarnt(E_X360_ACHIEVEMENT_COLLECT_5_STUNTS);
        }
        break;

    default:
        CGS_FAIL_AT("dodgy stunt type!", CGS_ARTIST_FILE, 535);
        break;
    }
}

// ----------------------------------------------------------------------------
// OnFindAllDriveThrus (X360 0x8235AE78) and OnFindAllCarParks (X360 0x8235AED8)
//   MOVED, not deleted -- see the OnBodyShop note above. Both bodies now live in
//   BrnGameStateAchievementManagerBase_DriveThru.cpp beside the new OnFindAllEvents.
// ----------------------------------------------------------------------------

// ----------------------------------------------------------------------------
// OnCollectAllStunts  (X360 0x8235AF38)
//   On collecting every element of a stunt type, fire the matching all-collected
//   achievement (JUMP -> 29, SMASH -> 28, BILLBOARD -> 27).
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnCollectAllStunts(StuntElementType leStuntType)
{
    switch (leStuntType)
    {
    case E_STUNT_ELEMENT_TYPE_JUMP:
        if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_COLLECT_ALL_JUMPS))
        {
            AchievementEarnt(E_X360_ACHIEVEMENT_COLLECT_ALL_JUMPS);
        }
        break;
    case E_STUNT_ELEMENT_TYPE_SMASH:
        if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_COLLECT_ALL_SMASHES))
        {
            AchievementEarnt(E_X360_ACHIEVEMENT_COLLECT_ALL_SMASHES);
        }
        break;
    case E_STUNT_ELEMENT_TYPE_BILLBOARD:
        if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_COLLECT_ALL_BILLBOARDS))
        {
            AchievementEarnt(E_X360_ACHIEVEMENT_COLLECT_ALL_BILLBOARDS);
        }
        break;
    default:
        CGS_FAIL_AT("dodgy stunt type!", CGS_ARTIST_FILE, 585);
        break;
    }
}

// ----------------------------------------------------------------------------
// OnBarrelRoll  (X360 0x8235B040)
//   Fire the barrel-roll achievement when a single jump performs >= 2 rolls.
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnBarrelRoll(s32 liNumRolls)
{
    if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_BARREL_ROLL)
        && liNumRolls >= KI_BARREL_ROLLS_FOR_ACHIEVEMENT)
    {
        AchievementEarnt(E_X360_ACHIEVEMENT_BARREL_ROLL);
    }
}

// ----------------------------------------------------------------------------
// OnFlatSpin  (X360 0x8235B0B8)
//   Fire the flat-spin achievement when a single spin reaches >= 360 degrees.
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnFlatSpin(f32 lfDegrees)
{
    if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_FLATSPIN) && lfDegrees >= KF_FLATSPIN_DEGREES)
    {
        AchievementEarnt(E_X360_ACHIEVEMENT_FLATSPIN);
    }
}

// ----------------------------------------------------------------------------
// OnPowerParking  (X360 0x8235B138)
//   Fire the power-park achievement when a single park reaches >= 100 cars.
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnPowerParking(s32 liNumCars)
{
    if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_POWER_PARK) && liNumCars >= KI_POWER_PARK_CARS)
    {
        AchievementEarnt(E_X360_ACHIEVEMENT_POWER_PARK);
    }
}

// ----------------------------------------------------------------------------
// OnGameCompletion  (X360 0x8235B1B0)
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnGameCompletion()
{
    if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_COMPLETE_GAME))
    {
        AchievementEarnt(E_X360_ACHIEVEMENT_COMPLETE_GAME);
    }
}

// ----------------------------------------------------------------------------
// OnTakedownChain
//   Fires the takedown-chain achievement (console id 0xE) the first time a chain
//   reaches ten. The console has no standalone symbol for this hook: it is inlined
//   at its sole call site, GameStateModule::ProcessTakedownEvents, where the
//   expansion is the identical virtual pair every sibling hook here uses --
//   vtable slot 1 with the id, branch out if already earnt, `cmpwi chain, 0xA`,
//   branch out if below, then vtable slot 0 with the same id. Both virtuals are
//   protected, so the caller cannot name them; the hook is declared on this class
//   in the header for exactly that reason, and this is its body.
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnTakedownChain(s32 liChainLength)
{
    if (!IsAchievementEarnt(E_CONSOLE_ACHIEVEMENT_TAKEDOWN_CHAIN)
        && liChainLength >= KI_TAKEDOWN_CHAIN_FOR_ACHIEVEMENT)
    {
        AchievementEarnt(E_CONSOLE_ACHIEVEMENT_TAKEDOWN_CHAIN);
    }
}

// ----------------------------------------------------------------------------
// OnShowTimeMultiplier  (DWARF BrnGameStateAchievementManagerBase.h:153)
//   Fires the showtime-multiplier achievement (console id 0xD) the first time the
//   showtime score multiplier reaches ten. Like OnTakedownChain it has no standalone
//   console symbol: its sole caller, GameStateModule::UpdateShowtimeMode @0x82380EF8,
//   inlines it as its tail (crash-parity FX-SHOWTIME2, 2026-09-24):
//     0x8238112C/38  addis/addi r31 = this + 0x2C5B0    ; &mAchievementManager
//     0x82381130  lwz  r29, 0x20D4(this)             ; the argument: CrashModeScoring::miScoreMultiplier
//     0x82381134  li   r4, 0xD ; slot 1 (lwz 4(vtbl) ; bctrl @0x8238114C)   IsAchievementEarnt(13)
//     0x82381150  clrlwi/cmplwi ; bne -> out @0x82381158    ; already earnt
//     0x8238115C  cmpwi r29, 0xA ; blt -> out @0x82381160   ; SIGNED, below ten
//     0x82381168  li   r4, 0xD ; slot 0 (lwz 0(vtbl) ; bctrl @0x82381178)   AchievementEarnt(13)
//   The PS3 base (DecFIGS 0x23F824) is the same pair on its own id 21 with `cmpwi 9 ; bgt`
//   (> 9 == >= 10); AchievementManagerPS3's override adds a PS3-only 5x step (id 9), which the
//   console's inlined base does not have.
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnShowTimeMultiplier(s32 liMultiplier)
{
    if (!IsAchievementEarnt(E_CONSOLE_ACHIEVEMENT_SHOWTIME_MULTIPLIER)
        && liMultiplier >= KI_SHOWTIME_MULTIPLIER_FOR_ACHIEVEMENT)
    {
        AchievementEarnt(E_CONSOLE_ACHIEVEMENT_SHOWTIME_MULTIPLIER);
    }
}

// ----------------------------------------------------------------------------
// OnBoostChain  (DWARF BrnGameStateAchievementManagerBase.h:163)
//   Console id 0x12 at a chain of twenty burnouts. ARTIST has it only expanded, in
//   GameStateModule::PostWorldUpdate (0x8238F840..0x8238F888: slot 1, `cmpwi r28, 0x14 ; blt`, slot 0).
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnBoostChain(s32 liChainLength)
{
    if (!IsAchievementEarnt(E_CONSOLE_ACHIEVEMENT_BOOST_CHAIN)
        && liChainLength >= KI_BOOST_CHAIN_FOR_ACHIEVEMENT)
    {
        AchievementEarnt(E_CONSOLE_ACHIEVEMENT_BOOST_CHAIN);
    }
}

}

// ----------------------------------------------------------------------------
// KAE_LICENSE_ACHIEVEMENTS: six native u32 entries at ARTIST8202AF68.
const EAchievement KAE_LICENSE_ACHIEVEMENTS[6] =
{
    static_cast<EAchievement>(6),
    static_cast<EAchievement>(10),
    static_cast<EAchievement>(15),
    static_cast<EAchievement>(19),
    static_cast<EAchievement>(23),
    static_cast<EAchievement>(33),
};

#undef CGS_ARTIST_FILE

// ================================================================================================
// Folded back from the x360 tree's split BrnGameStateAchievementManagerBase_DriveThru.cpp (functions of this file; its
// duplicate E_X360_ACHIEVEMENT_* ids are the ones defined above).
// ================================================================================================
// ============================================================================
// b5-decomp/src/GameSource/GameState/AchievementManager/BrnGameStateAchievementManagerBase_DriveThru.cpp
// ============================================================================
// A SPLIT of BrnGameStateAchievementManagerBase.cpp, not a second copy: the four bodies below
// were MOVED out of that file (see the pointer comments left in their place), so there is no ODR
// fork and mounting both files together is still legal.
//
// WHY THE SPLIT EXISTS. The drive-thru chain is mounted -- BrnDriveThruManager.cpp's
// HandleDriveThru / ProcessDriveThru call OnFindAllCarParks and OnBodyShop, and
// GameStateModule::CheckForAllEventsBeingFound needs OnFindAllEvents -- but the parent TU is
// DELIBERATELY NOT MOUNTED, and for a measured reason recorded in tools/build/build_game_exe.bat:
// mounting the whole base costs unresolved externals that have no definition anywhere in the tree
// (ScoringSystem::GetPlayerScore / GetPlayerModeCrashes / GetPlayerModeTakedowns /
// GetNumberOfTakedownsAgainst, ProgressionManager::GetCarChallengeWinCount /
// GetCollectedStuntElementCount / GetProfileTotalTakedowns), all pulled in by the OTHER gameplay
// hooks. Re-measured 2026-08-27: six of the original eight are still bodiless, so that note is
// current, not stale. ⛔ And "nothing calls them, /OPT:REF strips them" is NOT a defence -- the
// linker resolves before it discards.
//
// The four hooks here reach only the two protected virtuals and ONE ScoringSystem accessor
// (GetNewlyWreckedCarCount, bodied this wave in BrnScoringSystem_Queries.cpp), so this slice
// mounts for ZERO new unresolved externals. ⭐ DELETE-WHEN the seven symbols above land and the
// parent TU is mounted whole: fold these four back and drop this file.
//
// Ids stay X360-SKU numbering, spelled the same way and for the same reason as the parent TU's
// anonymous-namespace block (the X360 numbers its achievements differently from the PS3 DWARF
// EAchievement enum, so a raw id cannot be spelled with a PS3 enumerator name).
// ----------------------------------------------------------------------------



namespace BrnGameState
{

namespace
{
    // ---- X360-attested achievement ids (raw integers from the X360 .text). ----
    // FLAG: X360-SKU numbering; intentionally NOT the PS3 EAchievement names/values. Every value
    // is the live `li r4, <id>` immediate at the named call site.
    const EAchievement E_X360_ACHIEVEMENT_FIND_ALL_EVENTS          = static_cast<EAchievement>(25); // (see OnFindAllEvents)
}

// ----------------------------------------------------------------------------
// OnBodyShop  (X360 0x8235AA18)
//   Fires REPAIR_FIRST_WRECKED_CAR unconditionally (first time). Then, in
//   ROAD_RAGE (mode == 3) with exactly one car newly wrecked-but-not-repaired,
//   fires the road-rage repair shutdown achievement (id 8).
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnBodyShop(GameStateModuleIO::EGameModeType leGameMode)
{
    if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_REPAIR_FIRST_WRECKED_CAR))
    {
        AchievementEarnt(E_X360_ACHIEVEMENT_REPAIR_FIRST_WRECKED_CAR);
    }

    if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_SHUTDOWN_ROADRAGE_VAN)
        && leGameMode == GameStateModuleIO::E_MODE_ROAD_RAGE
        && mpScoringSystem->GetNewlyWreckedCarCount() == 1)
    {
        AchievementEarnt(E_X360_ACHIEVEMENT_SHUTDOWN_ROADRAGE_VAN);
    }
}

// ----------------------------------------------------------------------------
// OnStuntRunMultiplier  (DWARF BrnGameStateAchievementManagerBase.h:148)
// ----------------------------------------------------------------------------
// Empty on this console: StuntModeScoring::EndCombo's call (0x82321660) lands on a folded lone `blr` (0x8284CB38).
void AchievementManagerBase::OnStuntRunMultiplier(s32 liMultiplier)
{
    (void)liMultiplier;
}

// (OnGameCompletion @0x8235B1B0 lived here as a duplicate of the base TU's body; the base TU
//  BrnGameStateAchievementManagerBase.cpp is MOUNTED as of 2026-09-03, so the copy is gone -- LNK2005.)

// ----------------------------------------------------------------------------
// OnFindAllDriveThrus  (X360 0x8235AE78)
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnFindAllDriveThrus()
{
    if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_FIND_ALL_DRIVE_THRUS))
    {
        AchievementEarnt(E_X360_ACHIEVEMENT_FIND_ALL_DRIVE_THRUS);
    }
}

// ----------------------------------------------------------------------------
// OnFindAllCarParks  (X360 0x8235AED8)
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnFindAllCarParks()
{
    if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_FIND_ALL_CARPARKS))
    {
        AchievementEarnt(E_X360_ACHIEVEMENT_FIND_ALL_CARPARKS);
    }
}

// ----------------------------------------------------------------------------
// OnFindAllEvents  --  the id-25 member of the OnFindAll* family.
//
// ⚠️ THIS ONE HAS NO STANDALONE X360 SYMBOL: the console INLINES it into
// GameStateModule::CheckForAllEventsBeingFound @0x82382460, whose tail is, verbatim:
//     addis r31, r26, 3 / addi r31, r31, -0x3A50   ; gsm + 181680 == mAchievementManager
//     li    r4, 0x19                               ; 25
//     lwz   r11, 0(r31) / lwz r11, 4(r11) / bctrl  ; vtable slot 1 -> IsAchievementEarnt(25)
//     if the byte comes back 0:
//       lwz r11, 0(r31) / lwz r11, 0(r11) / li r4, 0x19 / bctrl   ; slot 0 -> AchievementEarnt(25)
// -- byte for byte the body of OnFindAllCarParks and OnFindAllDriveThrus above with a different
// id. That is the ATTESTED part.
//
// ⭐ AND THE METHOD ITSELF IS DWARF-ATTESTED, not an inference: the DecFIGS declaration list for
// this class carries `void OnFindAllEvents()` (BrnGameStateAchievementManagerBase.h:128) right
// beside OnShutdown / OnDrivenDistance, and the recon header has been declaring it -- bodiless --
// since it was written. Two independent things had to agree for it to be the right home and they
// do: the DWARF names the method, and both virtuals are `protected` in that same DWARF (:219 /
// :224), so GameStateModule could never have named them directly. The only judgement call left is
// the ID, and 25 is the live `li r4, 0x19` at 0x823824F0 / 0x8238251C.
// ----------------------------------------------------------------------------
void AchievementManagerBase::OnFindAllEvents()
{
    if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_FIND_ALL_EVENTS))
    {
        AchievementEarnt(E_X360_ACHIEVEMENT_FIND_ALL_EVENTS);
    }
}

}   // namespace BrnGameState

// ================================================================================================
// Folded back from the x360 tree's split BrnGameStateAchievementManagerBase_RoadRules.cpp (functions of this file; its
// duplicate E_X360_ACHIEVEMENT_* ids are the ones defined above).
// ================================================================================================

namespace BrnGameState
{
namespace
{
    // X360 SKU ids used by ARTIST 0x8235ACF8.
}

// X360 0x8235ACF8. Completing either complete road-rule set awards its
// corresponding achievement once; any other score type is an authored assert.
void AchievementManagerBase::OnSetAllRoadRules(BrnStreetData::ScoreType leScoreType)
{
    // ARTIST 0x8235AD0C..0x8235AD14: one unsigned compare against 1 with the two arms after the assert, a switch.
    switch (leScoreType)
    {
    case BrnStreetData::E_SCORE_TYPE_TIME:
        if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_SET_ALL_ROAD_RULE_TIME))
        {
            AchievementEarnt(E_X360_ACHIEVEMENT_SET_ALL_ROAD_RULE_TIME);
        }
        break;
    case BrnStreetData::E_SCORE_TYPE_CRASH:
        if (!IsAchievementEarnt(E_X360_ACHIEVEMENT_SET_ALL_ROAD_RULE_CRASH))
        {
            AchievementEarnt(E_X360_ACHIEVEMENT_SET_ALL_ROAD_RULE_CRASH);
        }
        break;
    default:
        CGS_FAIL_AT("dodgy road rule type!", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/AchievementManager/BrnGameStateAchievementManagerBase.cpp", 290);
        break;
    }
}
}
