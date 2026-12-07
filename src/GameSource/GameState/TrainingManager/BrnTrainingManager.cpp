// ============================================================================
// b5-decomp/src/GameSource/GameState/TrainingManager/BrnTrainingManager.cpp
// ============================================================================
// Bodies for BrnGameState::TrainingManager -- the Easy Drive training-tip manager.
// Layout home + member docs live in BrnTrainingManager.h. Each function below is
// reconstructed store-for-store from the X360 pseudocode/asm (addresses noted per body);
// every member access is BY NAME against the DWARF-attested, X360-offset-gated layout.
//
// Cross-TU reads (GameStateModule internal state, the embedded RaceCar output interface,
// BrnProgression::Profile training-flag accessors, ProgressionManager::GetProfile,
// GameStateModule::RequestPause) are expressed through the NAMED accessors additively
// declared on those types' minimal-slice homes (each flagged there).
//
// (2026-08-16, tutorial-ticker leg) SendTrainingTickerMessage @0x82388940 is now BODIED here
// -- it was previously declared-only, which is what stopped TriggerAnyFollowOnTrainingTips
// from linking. See its banner below; it is the producer of the bottom-of-screen tutorial
// text the game never shows today.
//
// ⭐⭐ (2026-08-24, [tut-ticker] wave) THE WHOLE MANAGER IS BODIED NOW. The old banner parked
// RequestTraining (0x82365B20) and IsTipAllowedInGameMode (0x823590A0) as "deep, un-homed
// offsets with no recoverable member name". Every one of those offsets has since been
// identified against committed, named members -- none needed fabricating:
//   gsm+42300 / gsm+42304   == mModeManager.mfTimeInFreeBurn / mfTimeInMode
//                              (ModeManager +0x951C/+0x9520; identity proven from the
//                              accumulate/reset writers in ModeManager::PreWorldUpdate
//                              @0x823537B8 -- see BrnModeManager.h)
//   gsm+183744              == mCarSelectManager.mJunkyardId (CarSelectManager +0x20)
//   gsm+232288              == miSimPauseFlags (IsAnythingPaused, already named)
//   gsm+7604 / gsm+7608     == mModeManager.meCurrentGameModeType / mpCurrentGameMode
//   gsm+245952              == (the one true gap) a byte with NO writer anywhere in the
//                              30,084-function export set; see ShouldAllowTimedTutorialTips
//   iface+10328/10332/10336 == mePlayerActiveRaceCarIndex / mePlayerEngineState /
//                              mbIsPlayerCarActive (the interface's named trio)
//   profile+108             == mfInCarTimePlayed        profile+42512 == muMedalCountFromTheStart
//   profile+117948          == meCurrentCarType         profile+117952 == maHasPlayerSeenTraining
// Newly bodied this wave: Construct (PS3 0x241DE0), Update (0x823937D0), RequestTraining,
// IsTipAllowedInGameMode, PlayNewAtomikaFreeburnVO (0x82365FC8), and the DriveThruManager
// accessor quartet (IsTipPending / GetProfile / GetTimeSinceLastTip / RequestTip).
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/TrainingManager/BrnTrainingManager.cpp"
#include "GameSource/GameState/TrainingManager/BrnTrainingManager.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/GameState/BrnGameStateModule.h"
#include "GameSource/GameState/BrnGameStateModuleIO.h"
#include "GameSource/GameState/BrnGameActions.h"
#include "GameSource/GameState/Progression/BrnProgressionManager.h"
#include "GameSource/GameState/Progression/BrnProfile.h"
#include "GameSource/GameState/SharedIO/BrnGameStateModuleInputIOInterfaces.h"

#include "GameSource/GameState/ModeManager/BrnModeManager.h"       // the two mode clocks + current mode
#include "GameSource/GameState/ModeManager/GameModes/BrnGameMode.h" // GameMode::GetCurrentState (the boost-tip gate)
#include "GameSource/GameState/CarSelect/BrnCarSelectManager.h"    // CarSelectManager::GetJunkyardId
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"  // CgsModule::VariableEventQueue<13312,16>::AddEvent

#include <cstring>   // std::memset (the 48-byte junkyard-drive-thru record)
#include <xtl.h>

namespace BrnGameState
{
    // ---- DWARF BrnTrainingManager.cpp:40..85, the file-scope constants in DWARF order ----------------
    // Values read from ARTIST's .rdata (the unity's TrainingManager block 0x8202AE3C..0x8202AE80);
    // KU_TIMED_TIPS_COUNT and KI_NUM_ATOMIKA_CRASHFM_VOS are integers the compiler folds.
    const f32 KF_DEFAULT_TIME_OUT = 16.0f;                                   // :40  0x8202AE3C
    const BrnProgression::ETrainingType KAE_TIMED_TIPS[4] =                  // :43  0x8202AE40
    {
        BrnProgression::E_TRAINING_TYPE_MAP_INFORMATION,
        BrnProgression::E_TRAINING_TYPE_INTRO_TO_ONLINE_1,
        BrnProgression::E_TRAINING_TYPE_INTRO_TO_ONLINE_2,
        BrnProgression::E_TRAINING_TYPE_INTRO_TO_ONLINE_3
    };
    const f32 KAF_TIME_UNTIL_EACH_TIMED_TIP[4] = { 600.0f, 2700.0f, 5400.0f, 10800.0f };   // :51  0x8202AE50
    const u32 KAU_WINS_UNTIL_EACH_TIMED_TIP[4] = { 1, 8, 20, 40 };                          // :59  0x8202AE60
    const u32 KU_TIMED_TIPS_COUNT = 4;                                                       // :67
    const f32 KF_MIN_TIME_BETWEEN_TRAINING = 5.0f;                                           // :71  0x8202AE70
    const f32 KF_MIN_TIME_BETWEEN_ATOMIKA_CRASHFM_VOS = 600.0f;                              // :74  0x8202AE74
    const f32 KF_MIN_TIME_BETWEEN_BOOST_TRAINING = 600.0f;                                   // :77  0x8202AE78
    const f32 KF_MIN_TIME_IN_EVENT_FOR_BOOST_TRAINING = 30.0f;                               // :80  0x8202AE7C
    const s32 KI_NUM_ATOMIKA_CRASHFM_VOS = 108;                                              // :82
    const f32 KF_MAX_TIMED_PLAYED_FOR_NOOB_TRAINING_TIPS = 2400.0f;                          // :85  0x8202AE80

namespace
{
    // The X360 reason bitflag passed to GameStateModule::RequestPause for a training-driven pause.
    const s32 KI_PAUSE_REASON_TRAINING = 64;           // (0x40)
}

// ---------------------------------------------------------------------------
// OnTogglePictureParadise -- X360 0x82359010.
// Latches the "in Picture Paradise" flag (the X360 stores the bool arg at this+0x14).
// ---------------------------------------------------------------------------
void TrainingManager::OnTogglePictureParadise(bool lbActive)
{
    mbInPictureParadise = lbActive;
}

// ---------------------------------------------------------------------------
// OnEnableTrainingTips -- X360 0x82359018.
// Latches the global "training tips enabled" flag (the X360 stores the bool arg at this+0x16).
// ---------------------------------------------------------------------------
void TrainingManager::OnEnableTrainingTips(bool lbActive)
{
    mbTipsEnabled = lbActive;
}

// ---------------------------------------------------------------------------
// OnVoiceoverFinished -- X360 0x82359020.
// The sound layer's "training voiceover finished" hook. Only acts if a message has been
// playing for more than 1 second (mfStateTime > 1.0) and the FSM is mid-message; then asserts
// the FSM is in a playing/waiting-for-unpause state and marks the voiceover finished so the
// next Update can advance the FSM.
// ---------------------------------------------------------------------------
void TrainingManager::OnVoiceoverFinished()
{
    if (mfStateTime > 1.0f)
    {
        if (meTrainingState != E_TRAINING_STATE_INACTIVE)
        {
            CGS_ASSERT_AT(meTrainingState == E_TRAINING_STATE_PLAYING_MESSAGE ||
                       meTrainingState == E_TRAINING_STATE_WAITINGFORUNPAUSE,
                "meTrainingState == E_TRAINING_STATE_PLAYING_MESSAGE || meTrainingState == E_TRAINING_STATE_WAITINGFORUNPAUSE",
                    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
                    "../GameState/TrainingManager/BrnTrainingManager.cpp", 582 /* ARTIST 0x8235906C */);

            mbVoiceoverFinishedLastFrame = true;
        }
    }
}

// ---------------------------------------------------------------------------
// DoesTrainingPauseGame -- X360 0x823593C0.
// Never pauses in an online game mode; otherwise a fixed allow-list of "intro / mode
// explanation" tip types pause the world, the rest do not. (The X360 lowers the allow-list to
// a jump table over leTrainingType; reproduced here as an explicit case set.)
// ---------------------------------------------------------------------------
bool TrainingManager::DoesTrainingPauseGame(BrnProgression::ETrainingType leTrainingType)
{
    if (mpGameStateModule->IsOnlineGameMode())
        return false;

    switch (leTrainingType)
    {
        case BrnProgression::E_TRAINING_TYPE_LEAVES_JUNKYARD:        // 0
        case BrnProgression::E_TRAINING_TYPE_MAP_APPEARS:           // 1
        case BrnProgression::E_TRAINING_TYPE_START_ENGINE:          // 2
        case BrnProgression::E_TRAINING_TYPE_DISCOVERS_EVENT:       // 8
        case BrnProgression::E_TRAINING_TYPE_POINT_TO_POINT_EVENT:  // 9
        case BrnProgression::E_TRAINING_TYPE_OTHER_DRIVER:          // 16
        case BrnProgression::E_TRAINING_TYPE_CORRECT_CAR_FOR_CHALLENGE: // 24
        case BrnProgression::E_TRAINING_TYPE_WRONG_CAR_FOR_CHALLENGE:   // 25
        case BrnProgression::E_TRAINING_TYPE_ROAD_RULES_ON:         // 26
        case BrnProgression::E_TRAINING_TYPE_ROAD_RULES_FORCE_ON:   // 27
        case BrnProgression::E_TRAINING_TYPE_CRASH_ROAD_RULES_ON:   // 28
        case BrnProgression::E_TRAINING_TYPE_MAP_INFORMATION:       // 38
        case BrnProgression::E_TRAINING_TYPE_TAKEDOWN:              // 40
        case BrnProgression::E_TRAINING_TYPE_INTRO_TO_ONLINE_1:     // 41
            return true;
        default:
            return false;
    }
}

// ---------------------------------------------------------------------------
// ForceUnpause -- X360 0x823888F0.
// If the current training type would have paused the game, push the "training unpause"
// GameAction onto the queue. (The X360 builds a 1-byte stack record -- left uninitialised in the
// pseudocode -- and AddEvents it with type 151 / size 1.)
// ---------------------------------------------------------------------------
void TrainingManager::ForceUnpause(GameStateModuleIO::GameActionQueue* lpGameActionQueue)
{
    if (DoesTrainingPauseGame(meCurrentTrainingType))
    {
        GameStateModuleIO::GameTrainingUnpauseAction lAction;   // DWARF cpp:601; never written
        lpGameActionQueue->AddGameAction(lAction);
    }
}

// ---------------------------------------------------------------------------
// TriggerAnyFollowOnTrainingTips -- X360 0x823889C8.
// When a tip finishes, fire any follow-on tip it chains to:
//   * after LEAVES_JUNKYARD (0): request MAP_APPEARS (1), then push a "show sat-nav" GameAction.
//   * after MAP_APPEARS (1):     request START_ENGINE (2).
// Then, if a tip is now pending (meTrainingState == PENDING_MESSAGE), send its ticker message,
// advance the FSM to PLAYING_MESSAGE, and -- unless a pause is suppressed -- if the newly-latched
// tip pauses the game while the just-finished one did NOT, request the pause and push the
// "training pause" GameAction.
// ---------------------------------------------------------------------------
void TrainingManager::TriggerAnyFollowOnTrainingTips(
    BrnProgression::ETrainingType leFinishedTrainingType,
    GameStateModuleIO::GameActionQueue* lpGameActionQueue)
{
    switch (leFinishedTrainingType)   // ARTIST 0x823889E0: cmplwi 1 / blt (case 0) / bne (no case)
    {
    case BrnProgression::E_TRAINING_TYPE_LEAVES_JUNKYARD:
        {   // DWARF lexical block, BrnTrainingManager.cpp:891
            RequestTraining(BrnProgression::E_TRAINING_TYPE_MAP_APPEARS);
            GameStateModuleIO::ShowSatNavAction lShowSatNavAction;
            lShowSatNavAction.mbShow = true;
            lpGameActionQueue->AddGameAction(lShowSatNavAction);
        }
        break;
    case BrnProgression::E_TRAINING_TYPE_MAP_APPEARS:
        RequestTraining(BrnProgression::E_TRAINING_TYPE_START_ENGINE);
        break;
    }

    if (meTrainingState == E_TRAINING_STATE_PENDING_MESSAGE)
    {
        SendTrainingTickerMessage(lpGameActionQueue);
        meTrainingState = E_TRAINING_STATE_PLAYING_MESSAGE;

        if (!mpGameStateModule->IsAnythingPaused())
        {
            if (DoesTrainingPauseGame(meCurrentTrainingType) &&
                !DoesTrainingPauseGame(leFinishedTrainingType))
            {
                mpGameStateModule->RequestPause(BrnGameState::GameStateModule::E_PAUSE_GAME_TRAINING, lpGameActionQueue, false, false);

                GameStateModuleIO::GameTrainingPauseAction lAction;   // DWARF cpp:927; never written
                lpGameActionQueue->AddGameAction(lAction);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// SendTrainingTickerMessage -- X360 0x82388940 (BrnTrainingManager.cpp:794).
//
// ⭐ THIS IS THE FUNCTION THAT ASKS FOR THE BOTTOM-OF-SCREEN TUTORIAL TEXT. It was
// declared-only in the header ("body lands when SendTrainingTickerMessage is
// reconstructed"), so TriggerAnyFollowOnTrainingTips called a symbol no TU defined and this
// whole TU could never be mounted. Bodied here store-for-store; it reaches nothing this TU
// does not already own.
//
// The X360, in order:
//   1. copies meCurrentTrainingType (*(this+4)) into a 4-byte stack slot and AddEvents it
//      onto the GameAction queue as type 148 / size 4,
//   2. forms the Profile as mpProgressionManager + 368 (GetProfile inlined, the same
//      `+368` DEBUG_ClearTrainingFlags reaches through the named accessor) and asserts it
//      is non-NULL (the `v3 == -368` test is the compiler's null check on the base),
//   3. marks the tip already-seen: Profile::SetTrainingAlreadySeen(meCurrentTrainingType).
//
// ⚠️ THE MARK-AS-SEEN IS PART OF THE SEND, NOT OF THE FSM. It happens here, before the
// message has been shown, so a tip that is queued once is never queued again even if the
// ticker drops it. Keep them together.
// ---------------------------------------------------------------------------
void TrainingManager::SendTrainingTickerMessage(GameStateModuleIO::GameActionQueue* lpGameActionQueue)
{
    // The payload is the training type itself (4 bytes), DWARF GameTrainingAction (cpp:786).
    GameStateModuleIO::GameTrainingAction lAction;
    lAction.meTrainingType = meCurrentTrainingType;
    lpGameActionQueue->AddGameAction(lAction);

    BrnProgression::Profile* lpProfile = mpProgressionManager->GetProfile();
    CGS_ASSERT_AT(lpProfile, "lpProfile", CGS_ARTIST_FILE, 794);   // BrnTrainingManager.cpp:794
    lpProfile->SetTrainingAlreadySeen(meCurrentTrainingType);
}

// ---------------------------------------------------------------------------
// DEBUG_ClearTrainingFlags -- X360 0x82366050.
// DEBUG-only: clear the player's persisted training flags via the Profile. The X360 reaches the
// Profile through the ProgressionManager back-pointer (asserting it is non-null) and zeroes the
// training-flag bitfield region; that region's exact layout belongs to the Profile TU, so this
// body calls the named Profile::ClearTrainingFlags accessor.
// ---------------------------------------------------------------------------
void TrainingManager::DEBUG_ClearTrainingFlags()
{
    BrnProgression::Profile* lpProfile = mpProgressionManager->GetProfile();
    CGS_ASSERT_AT(lpProfile, "lpProfile", CGS_ARTIST_FILE, 975);
    lpProfile->ClearTrainingFlags();
}

// ---------------------------------------------------------------------------
// Construct -- ARTIST 0x82380584..0x823805C4, inlined in GameStateModule::Construct.
//   +16 mfStateTime = 0            +4  meCurrentTrainingType = -1     +22 mbTipsEnabled = 1
//   +8  mpProgressionManager       +12 mpGameStateModule              +28 mfLastBoostMessagePlayTime = -600
//   +36 mbGotAirBefore = 0         +0  meTrainingState = 0            +20 mbInPictureParadise = 0
//   +21 mbIsOnlinePossible = 0     +23 mbVoiceoverFinishedLastFrame = 0
//   +24 mfLastMessageFinishedTime = 0                 +32 miNextAtomikaFreeburnVoIndex = 0
// (the -600 seed lets the first boost tip pass its 600-second spacing gate immediately.)
// ---------------------------------------------------------------------------
void TrainingManager::Construct(BrnProgression::ProgressionManager* lpProgressionManager,
                                GameStateModule* lpGameStateModule)
{
    meTrainingState              = E_TRAINING_STATE_INACTIVE;
    meCurrentTrainingType        = static_cast<BrnProgression::ETrainingType>(-1);
    mbInPictureParadise          = false;
    mbIsOnlinePossible           = false;
    mfLastMessageFinishedTime    = 0.0f;
    mbTipsEnabled                = true;
    mfStateTime                  = 0.0f;
    mbVoiceoverFinishedLastFrame = false;
    mpProgressionManager         = lpProgressionManager;
    mpGameStateModule            = lpGameStateModule;
    miNextAtomikaFreeburnVoIndex = 0;
    mfLastBoostMessagePlayTime   = -600.0f;
    mbGotAirBefore               = false;
}

// ---------------------------------------------------------------------------
// ⭐⭐ Update -- X360 0x823937D0 (DWARF BrnTrainingManager.cpp:144). The training FSM tick.
// The case order is the source order DWARF's block lines give (:164 WAIT_FOR_MESSAGE, :181 INACTIVE,
// :236 PENDING_MESSAGE, :301 PLAYING_MESSAGE) and ARTIST's jump table lays out the same way
// (0x82393834, 0x82393894, 0x82393A34, 0x82393C6C).
// ---------------------------------------------------------------------------
void TrainingManager::Update(const GameStateModuleIO::PreWorldInputBuffer* lpInput,
                             GameStateModuleIO::GameActionQueue* lpGameActionQueue,
                             BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface*
                                 lpActiveRaceCarInterface,
                             f32 lfGameTimeStep, bool lbAllowTimedTutorialTips)
{
    // The console's interface parameter (r6) is carried but not read by this body's own arms
    // (the reads go through mpGameStateModule); kept for the console signature.
    (void)lpActiveRaceCarInterface;

    // `v12 = a4 + *(this+16); *(this+16) = v12` -- accumulate first, and the case-2 test uses
    // the ALREADY-ACCUMULATED value.
    mfStateTime += lfGameTimeStep;

    switch (meTrainingState)
    {
        case E_TRAINING_STATE_WAIT_FOR_MESSAGE:  // 4 -- the LEAVES_JUNKYARD settle wait
        {
            if (meCurrentTrainingType == BrnProgression::E_TRAINING_TYPE_LEAVES_JUNKYARD)
            {
                // DWARF lexical block, cpp:164. ARTIST 0x82393840..0x82393858 stores only the
                // two fields the record needs (mbIsDriveThru at +0x2C, meCarControl at +0x00).
                GameStateModuleIO::SetPlayerCarDriverAction lSetPlayerCarDriverAction;
                lSetPlayerCarDriverAction.mbIsDriveThru = false;
                lSetPlayerCarDriverAction.meCarControl  = BrnWorld::E_CAR_CONTROL_NONE;
                lpGameActionQueue->AddGameAction(lSetPlayerCarDriverAction);

                if (mpGameStateModule->GetModeManager()->GetTimeInFreeBurn() > 3.0f)
                {
                    meTrainingState = E_TRAINING_STATE_PENDING_MESSAGE;
                }
            }
            break;
        }

        case E_TRAINING_STATE_INACTIVE:   // 0 -- the ambient timed-tip scan
        {
            const BrnProgression::Profile* lpProfile = mpProgressionManager->GetProfile();   // DWARF :181
            CGS_ASSERT_AT(lpProfile, "lpProfile", CGS_ARTIST_FILE, 184);

            UpdateOnlinePossible(lpInput);

            // `((mbInPictureParadise ^ 1) & a6) != 0` (PS3 0x2C5724; ARTIST 0x823938D4..0x823938F4)
            if (!mbInPictureParadise && lbAllowTimedTutorialTips)
            {
                for (u32 luIndex = 0; luIndex < KU_TIMED_TIPS_COUNT; ++luIndex)   // DWARF :194
                {
                    if (!lpProfile->HasPlayerSeenTrainingType(KAE_TIMED_TIPS[luIndex]) &&
                        (lpProfile->GetInCarTimePlayed() > KAF_TIME_UNTIL_EACH_TIMED_TIP[luIndex] ||
                         lpProfile->GetMedalCountFromTheStart() == KAU_WINS_UNTIL_EACH_TIMED_TIP[luIndex]))
                    {
                        RequestTraining(KAE_TIMED_TIPS[luIndex]);
                    }
                }

                if ((lpProfile->GetInCarTimePlayed() - mfLastMessageFinishedTime) >
                        KF_MIN_TIME_BETWEEN_ATOMIKA_CRASHFM_VOS &&
                    mpGameStateModule->GetModeManager()->GetTimeInFreeBurn() > 5.0f)
                {
                    PlayNewAtomikaFreeburnVO();
                }
            }

            // The per-rank licence tip (rank 1..6 -> TRAFFIC_D.._ELITE_LICENSE). DWARF :214;
            // the PS3 names the table Update(...)::KAE_TRAFFIC_LICENSE_TICKERS (a function static).
            if (mpProgressionManager->GetProgressionRank() > 0)
            {
                static const BrnProgression::ETrainingType KAE_TRAFFIC_LICENSE_TICKERS[6] =
                {
                    BrnProgression::E_TRAINING_TRAFFIC_LICENSE_D,
                    BrnProgression::E_TRAINING_TRAFFIC_LICENSE_C,
                    BrnProgression::E_TRAINING_TRAFFIC_LICENSE_B,
                    BrnProgression::E_TRAINING_TRAFFIC_LICENSE_A,
                    BrnProgression::E_TRAINING_TRAFFIC_LICENSE_BURNOUT,
                    BrnProgression::E_TRAINING_TRAFFIC_LICENSE_ELITE
                };
                if (!lpProfile->HasPlayerSeenTrainingType(
                        KAE_TRAFFIC_LICENSE_TICKERS[mpProgressionManager->GetProgressionRank() - 1]) &&
                    mpGameStateModule->GetModeManager()->GetTimeInFreeBurn() > 5.0f)
                {
                    RequestTraining(
                        KAE_TRAFFIC_LICENSE_TICKERS[mpProgressionManager->GetProgressionRank() - 1]);
                }
            }
            break;
        }

        case E_TRAINING_STATE_PENDING_MESSAGE:   // 1 -- send the ticker (or swallow the tip)
        {
            // DWARF :236. The junkyard/licence intro tips force through even with tips disabled:
            // jpt cases {0,1,2,0x46..0x4C} -> forced.
            bool lbTipsEnabled = mbTipsEnabled;
            switch (meCurrentTrainingType)
            {
                case 0: case 1: case 2:
                case 0x46: case 0x47: case 0x48: case 0x49: case 0x4A: case 0x4B: case 0x4C:
                    lbTipsEnabled = true;
                    break;
                default:
                    break;
            }

            if (lbTipsEnabled)
            {
                SendTrainingTickerMessage(lpGameActionQueue);
                meTrainingState = E_TRAINING_STATE_PLAYING_MESSAGE;
                ResetStateTimer();

                if (!mpGameStateModule->IsAnythingPaused())
                {
                    if (DoesTrainingPauseGame(meCurrentTrainingType))
                    {
                        GameStateModuleIO::GameTrainingPauseAction lAction;   // DWARF :273; never written
                        lpGameActionQueue->AddGameAction(lAction);
                    }
                }
            }
            else
            {
                BrnProgression::Profile* lpProfile = mpProgressionManager->GetProfile();   // DWARF :281
                CGS_ASSERT_AT(lpProfile, "lpProfile", CGS_ARTIST_FILE, 283);
                lpProfile->SetTrainingAlreadySeen(meCurrentTrainingType);
                ResetStateTimer();
                meTrainingState = E_TRAINING_STATE_INACTIVE;
            }
            break;
        }

        case E_TRAINING_STATE_PLAYING_MESSAGE:   // 2 -- wait for the voiceover / the time-out
        {
            if (mfStateTime > KF_DEFAULT_TIME_OUT || mbVoiceoverFinishedLastFrame)
            {
                const BrnProgression::ETrainingType leFinishedTrainingType = meCurrentTrainingType;   // DWARF :301
                meTrainingState       = E_TRAINING_STATE_INACTIVE;
                meCurrentTrainingType = static_cast<BrnProgression::ETrainingType>(-1);

                TriggerAnyFollowOnTrainingTips(leFinishedTrainingType, lpGameActionQueue);

                // Unpause only when the finished tip paused and the tip the follow-on may have
                // just latched does NOT pause (the console re-reads this+4 after the call).
                if (DoesTrainingPauseGame(leFinishedTrainingType) &&
                    !DoesTrainingPauseGame(meCurrentTrainingType))
                {
                    GameStateModuleIO::GameTrainingUnpauseAction lAction;   // DWARF :309; never written
                    lpGameActionQueue->AddGameAction(lAction);
                }

                // Finishing the START_ENGINE tip hands the car back to the entity module
                // (DWARF :318; ARTIST 0x82393CF8..0x82393D14 stores mbIsDriveThru and meCarControl).
                if (leFinishedTrainingType == BrnProgression::E_TRAINING_TYPE_START_ENGINE)
                {
                    GameStateModuleIO::SetPlayerCarDriverAction lSetPlayerCarDriverAction;
                    lSetPlayerCarDriverAction.mbIsDriveThru = false;
                    lSetPlayerCarDriverAction.meCarControl  = BrnWorld::E_CAR_CONTROL_ENTITY_MODULE;
                    lpGameActionQueue->AddGameAction(lSetPlayerCarDriverAction);
                }

                // ARTIST resets the timer before it reads the profile's in-car time (0x82393D18..).
                ResetStateTimer();
                mfLastMessageFinishedTime = mpProgressionManager->GetProfile()->GetInCarTimePlayed();
            }
            mbVoiceoverFinishedLastFrame = false;   // `*(v7+23) = 0`, every tick in this state
            break;
        }

        default:
            break;
    }
}

// ---------------------------------------------------------------------------
// ⭐ RequestTraining -- X360 0x82365B20, transcribed whole (the boost arm included). See the
// file banner for the offset->member identities.
// ---------------------------------------------------------------------------
void TrainingManager::RequestTraining(BrnProgression::ETrainingType leTrainingType)
{
    const u32 luType = static_cast<u32>(leTrainingType);
    if (luType >= 0x100u)
    {
        CGS_FAIL_AT(
                   "leTrainingType >= 0 && leTrainingType < BrnProgression::E_TRAINING_TYPE_COUNT", CGS_ARTIST_FILE, 355); // :355
    }

    // `if (!*v3 && !*(v3+20) && (v2 != 8 || *(gsm+42300) >= 30.0))`
    if (meTrainingState != E_TRAINING_STATE_INACTIVE || mbInPictureParadise)
    {
        return;
    }
    if (luType == BrnProgression::E_TRAINING_TYPE_DISCOVERS_EVENT &&
        mpGameStateModule->GetModeManager()->GetTimeInFreeBurn() < 30.0f)
    {
        return;
    }

    if (!IsTipAllowedInGameMode(leTrainingType))
    {
        return;
    }

    BrnProgression::Profile* lpProfile = mpProgressionManager->GetProfile();
    CGS_ASSERT_AT(lpProfile, "lpProfile", CGS_ARTIST_FILE, 382);   // :382

    u32 luResolvedType = luType;
    if (luType == 50u)
    {
        // ---- the boost-tip eligibility gauntlet (all reads named; see the banner) ----
        if ((lpProfile->GetInCarTimePlayed() - mfLastBoostMessagePlayTime) < KF_MIN_TIME_BETWEEN_BOOST_TRAINING)
        {
            return;
        }
        // `v6 = *(gsm+183744); if (v6) fail` -- a junkyard flow is active.
        if (mpGameStateModule->GetCarSelectManager()->GetJunkyardId() != 0)
        {
            return;
        }
        const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpcIface =
            mpGameStateModule->GetLastActiveRaceCarInterface();
        if (!lpcIface->IsPlayerCarActive())
        {
            return;
        }
        // `if (*(gsm+245952) || *(gsm+232288)) fail` -- the first read is the no-writer byte
        // (see ShouldAllowTimedTutorialTips' FLAG; reads as 0), the second is the pause mask.
        if (mpGameStateModule->IsAnythingPaused())
        {
            return;
        }
        // `v8 = *(gsm+7608); v9 = v8 && *(v8+40) == 2; if (!v9 ...) fail` -- a game mode must be
        // RUNNING (GameMode::meCurrentState @+0x28 == 2).
        const GameMode* lpcMode = mpGameStateModule->GetModeManager()->GetCurrentGameMode();
        if (lpcMode == 0 || lpcMode->GetCurrentState() != 2)
        {
            return;
        }
        if (mpGameStateModule->GetModeManager()->GetTimeInMode() < KF_MIN_TIME_IN_EVENT_FOR_BOOST_TRAINING)
        {
            return;
        }
        if (lpProfile->GetInCarTimePlayed() > KF_MAX_TIMED_PLAYED_FOR_NOOB_TRAINING_TIPS)
        {
            return;
        }
        // `if (!*(profile+117948)) { boost must be FULL }` -- only the Burnout-2-boost
        // (E_CARTYPE_DANGER == 0) cars gate on a full bar.
        if (lpProfile->GetCurrentCarType() == 0)
        {
            const BrnWorld::RaceCarEntityModuleIO::BoostOutputInfo*
                lpcBoostInfo = lpcIface->GetBoostOutputInfoN(lpcIface->GetPlayerActiveRaceCarIndex());
            CGS_ASSERT_AT(lpcBoostInfo, "lpBoostInfo", CGS_ARTIST_FILE, 412);   // :412
            if (!lpcBoostInfo->mbBoostIsFull)          // `*(v11+28)`
            {
                return;
            }
        }
        // Seen 50 already? walk 51..52 for the next unseen flavour.
        if (lpProfile->HasPlayerSeenTrainingType(static_cast<BrnProgression::ETrainingType>(50)))
        {
            u32 luNext = 50u;
            for (;;)
            {
                if (++luNext > 52u)
                {
                    return;
                }
                if (!lpProfile->HasPlayerSeenTrainingType(
                        static_cast<BrnProgression::ETrainingType>(luNext)))
                {
                    break;
                }
            }
            luResolvedType = luNext;
        }
    }

    const BrnProgression::ETrainingType leResolvedType =
        static_cast<BrnProgression::ETrainingType>(luResolvedType);
    if (lpProfile->HasPlayerSeenTrainingType(leResolvedType))
    {
        return;
    }

    // The 5-second spacing gate, bypassed for the intro/licence family {0,1,2,7,17,33,39}.
    switch (luResolvedType)
    {
        case 0: case 1: case 2: case 7: case 17: case 33: case 39:
            break;
        default:
            if ((lpProfile->GetInCarTimePlayed() - mfLastMessageFinishedTime) < KF_MIN_TIME_BETWEEN_TRAINING)
            {
                return;
            }
            break;
    }

    // Per-type prerequisite gates, expressed through the seen-bit they test:
    //   type 4  : `(*(profile+117956) & 1) == 0`      == !seen(0)  -> fail (junkyard drive-thru
    //             tip only after the LEAVES_JUNKYARD intro tip)
    //   41/42/43: `v12 & ror(1,5)`  == seen(27) -> fail; 41 also `v12 & 2` == seen(1) -> fail
    if (luResolvedType == 4u)
    {
        if (!lpProfile->HasPlayerSeenTrainingType(
                BrnProgression::E_TRAINING_TYPE_LEAVES_JUNKYARD))
        {
            return;
        }
    }
    else if (luResolvedType == 41u || luResolvedType == 42u || luResolvedType == 43u)
    {
        if (lpProfile->HasPlayerSeenTrainingType(
                BrnProgression::E_TRAINING_TYPE_ROAD_RULES_FORCE_ON))   // bit 27
        {
            return;
        }
        if (luResolvedType == 41u &&
            lpProfile->HasPlayerSeenTrainingType(
                BrnProgression::E_TRAINING_TYPE_MAP_APPEARS))           // bit 1
        {
            return;
        }
    }

    meCurrentTrainingType = leResolvedType;

    if (luResolvedType != 0u)
    {
        // type 58 (TRY_A_FLAT_SPIN): the FIRST air is swallowed (and swallowed for good once
        // the autorepair tip -- seen-bit 3 -- has played): `(*(profile+117956) & 8) || !gotAir`.
        if (luResolvedType == 58u &&
            (lpProfile->HasPlayerSeenTrainingType(
                 BrnProgression::E_TRAINING_TYPE_FIRST_USE_AUTOREPAIR) ||
             !mbGotAirBefore))
        {
            mbGotAirBefore = true;
        }
        else
        {
            if (luResolvedType >= 50u && luResolvedType <= 54u)
            {
                mfLastBoostMessagePlayTime = lpProfile->GetInCarTimePlayed();
            }
            meTrainingState = E_TRAINING_STATE_PENDING_MESSAGE;
        }
    }
    else
    {
        meTrainingState = E_TRAINING_STATE_WAIT_FOR_MESSAGE;   // LEAVES_JUNKYARD settles first
    }
}

// ---------------------------------------------------------------------------
// ⭐ IsTipAllowedInGameMode -- X360 0x823590A0, transcribed whole.
// ---------------------------------------------------------------------------
bool TrainingManager::IsTipAllowedInGameMode(BrnProgression::ETrainingType leTrainingType) const
{
    const s32 liType = static_cast<s32>(leTrainingType);

    // `if (a2 != 41 && a2 != 42 && a2 != 43 || *(this+21))` -- the online-intro tips need
    // online to be possible at all.
    if ((liType == 41 || liType == 42 || liType == 43) && !mbIsOnlinePossible)
    {
        return false;
    }

    // Type 38 (MAP_INFORMATION) additionally needs 5s of free-burn and the player's engine
    // RUNNING (iface+10328 != -1 && iface+10332 == 2 == E_ACTIVE_RACE_CAR_ENGINE_STATE_RUNNING).
    if (liType == 38)
    {
        const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpcIface =
            mpGameStateModule->GetLastActiveRaceCarInterface();
        // `*(iface+10328) != -1 && *(iface+10332) == 2` -- the player slot is set and its
        // engine state is RUNNING (the IsRaceCarEngineOn inline collapses to exactly that
        // when handed the player's own index).
        const bool lbEngineRunning =
            (lpcIface->GetPlayerActiveRaceCarIndex() != ::E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
            lpcIface->IsRaceCarEngineOn(lpcIface->GetPlayerActiveRaceCarIndex());
        if (!(mpGameStateModule->GetModeManager()->GetTimeInFreeBurn() >= 5.0f &&
              lbEngineRunning))
        {
            return false;
        }
    }

    // The mode-type dispatch (`v5 = *(gsm+7604)`).
    const s32 liModeType = static_cast<s32>(
        mpGameStateModule->GetModeManager()->GetCurrentGameModeType());
    switch (liModeType)
    {
        case -1:   // E_MODE_NONE (free roam)
        case 15:   // the free-burn lobby
        {
            if (liModeType == 15 ||
                mpGameStateModule->GetModeManager()->GetTimeInFreeBurn() < 5.0f)
            {
                // The "noob window": the challenge/online-intro tips are held back.
                switch (liType)
                {
                    case 8: case 24: case 25: case 41: case 42: case 43:
                        return false;
                    default:
                        return liType != 50;
                }
            }
            return liType != 50;
        }

        case 2:    // the two Showtime modes: only the mode-relevant tip set
        case 16:
        {
            if (liType == 20)
            {
                return false;
            }
            if (liType == 28)
            {
                return true;
            }
            if (liType == 50)
            {
                // The console's `if (a2 != 50) goto LABEL_17; break;` -- the break lands past
                // the whole dispatch on the trailing `return 0`, so the boost tip is NOT
                // allowed in Showtime even though 50 sits in the shared list below.
                return false;
            }
            break;   // -> LABEL_17
        }

        default:
            break;     // -> LABEL_17
    }

    // LABEL_17 -- the shared "allowed while a mode is running" list.
    switch (liType)
    {
        case 9: case 10: case 11: case 17: case 18: case 19: case 22: case 23:
        case 30: case 31: case 39: case 40: case 46: case 48: case 50: case 56:
        case 57: case 62: case 77:
            return true;
        default:
            return false;
    }
}

// ---------------------------------------------------------------------------
// PlayNewAtomikaFreeburnVO -- X360 0x82365FC8. Walk the 108 Atomika free-burn VO tips
// (ids 128 + miNextAtomikaFreeburnVoIndex ..) for the next unseen one and request it.
// ---------------------------------------------------------------------------
void TrainingManager::PlayNewAtomikaFreeburnVO()
{
    BrnProgression::Profile* lpProfile = mpProgressionManager->GetProfile();

    if (miNextAtomikaFreeburnVoIndex < KI_NUM_ATOMIKA_CRASHFM_VOS)
    {
        for (;;)
        {
            const s32 liVoTip = miNextAtomikaFreeburnVoIndex + 128;
            if (!lpProfile->HasPlayerSeenTrainingType(
                    static_cast<BrnProgression::ETrainingType>(liVoTip)))
            {
                RequestTraining(static_cast<BrnProgression::ETrainingType>(liVoTip));
                ++miNextAtomikaFreeburnVoIndex;
                return;
            }
            if (++miNextAtomikaFreeburnVoIndex >= KI_NUM_ATOMIKA_CRASHFM_VOS)
            {
                return;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// UpdateOnlinePossible -- DWARF BrnTrainingManager.cpp:808, local liConnectionStatus (:815).
// ARTIST has no out-of-line copy: Update inlines it (0x823938C4..0x82393900). Latches whether
// the active controller's profile is signed in to Live (XUSER_SIGNIN_STATE 2).
// ---------------------------------------------------------------------------
void TrainingManager::UpdateOnlinePossible(const GameStateModuleIO::PreWorldInputBuffer* lpInput)
{
    const s32 liConnectionStatus = XUserGetSigninState(static_cast<u32>(
        lpInput->GetControllerToGameStateInterface()->GetActiveControllerPort()));
    mbIsOnlinePossible = (liConnectionStatus == 2);
}

// ---------------------------------------------------------------------------
// [tut-ticker] the DriveThruManager accessor quartet (the header's additive-grow block said
// "bodies land with this TU" -- this is the TU landing). Each is the X360-inlined raw read
// its comment in the header names.
// ---------------------------------------------------------------------------
bool TrainingManager::IsTipPending() const
{
    return meTrainingState != E_TRAINING_STATE_INACTIVE;   // `*(this+0)` non-zero
}

BrnProgression::Profile* TrainingManager::GetProfile()
{
    return mpProgressionManager->GetProfile();             // `*(this+8) + 368`
}

f32 TrainingManager::GetTimeSinceLastTip() const
{
    // `(Profile+108) - (this+24)`
    return mpProgressionManager->GetProfile()->GetInCarTimePlayed() - mfLastMessageFinishedTime;
}

void TrainingManager::RequestTip(BrnProgression::ETrainingType leType)
{
    meTrainingState       = E_TRAINING_STATE_PENDING_MESSAGE;  // `*(this+0) = 1`
    meCurrentTrainingType = leType;                            // `*(this+4) = type`
}
}

#undef CGS_ARTIST_FILE
