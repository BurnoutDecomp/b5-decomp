// ============================================================================
// b5-decomp/src/GameSource/GameState/MugshotManager/BrnMugshotManager.cpp
// ============================================================================
// Bodies for BrnGameState::MugshotManager (home: BrnMugshotManager.h). Reconstructed
// store-for-store from the console build (the binary is authoritative for behaviour; the
// declared shape for names and types).
//
// The manager runs two parallel FSMs that ask the image/camera layer (via GameActions
// pushed onto the OutputBuffer's GameActionQueue) to capture and show mugshots:
//   * CAPTURE machine (meMugshotCaptureState): the local player's own mugshot.
//   * SHOW machine    (meMugshotShowState):    a remote player's mugshot.
//
// GAME-ACTION PAYLOADS (pushed via CgsModule::VariableEventQueue<13312,16>::AddEvent):
//   * type 213 (0xD5), 32 bytes -- the "start mugshot" action (the declaration record PaybackMugshotAction):
//        +0x00 CgsID mImageId; +0x08 show-car; +0x0C player-car; +0x10 state/index word;
//        +0x14 EImageType; +0x18 bool; +0x19 bool broadcast.
//   * type 214 (0xD6), 16 bytes -- the "abort mugshot capture" action (the declaration record AbortMugshotCaptureAction):
//        +0x00 aborted-show-car; +0x04 player-car; +0x08 EImageType; +0x0C bool.
// PaybackMugshotAction / AbortMugshotCaptureAction have their shared declarations in
// BrnGameActions.h. These file-local payloads remain the X360 store-by-store queue images; the
// assertions below pin their byte layouts to those shared types without changing producer stores
// or unwritten padding.
//
// ASSERT-PARITY NOTE: the console bakes the verbatim source path "d:\\p4\\b5_main\\...
// BrnMugshotManager.cpp" and the exact line numbers into every FireAssert. The house CGS_ASSERT
// macro emits __FILE__/__LINE__ instead; this is the project-wide benign assert-machinery YELLOW.
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/MugshotManager/BrnMugshotManager.cpp"
#include <cstddef> // offsetof (compile-time checks of the producer's byte records)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/GameState/MugshotManager/BrnMugshotManager.h"
#include "GameSource/GameState/BrnGameStateModule.h"
#include "GameSource/GameState/BrnGameActions.h"                 // typed payback mugshot action records
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"   // CgsModule::VariableEventQueue<13312,16>::AddEvent
#include "GameShared/GameClasses/Development/Log/CgsLog.h"         // gpDebugPrint ([mugshot] witness)
#define CGS_ARTIST_BRNNETWORKMODULEINGAMEPLAYERSTATUSINTERFACE_FILE "..\\..\\..\\GameSource\\Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h"
namespace BrnGameState
{
// PROVISIONAL NAME: ARTIST's block holds a 5.0 between KAC_COUNTY_NAMES (BrnGameStateDebugComponent.cpp) and KAI_MUGSHOT_PRIORITIES
// (0x8202AC00). Nothing reads it and neither DWARF nor the PS3 build has it; an unread word stays in the block only when the constant is
// external.
extern const f32 KF_UNREAD_8202ABFC = 5.0f;

namespace
{
    // --- KAI_MUGSHOT_PRIORITIES (declared in the home header as `extern int32_t[]`) ---------
    // Indexed by GameStateModuleIO::EImageType (0..6, the default meCaptureMugshotType == COUNT(6)
    // is a valid index). StartMugshotCapture only ever uses these for the RELATIVE comparison
    // `priority[new] < priority[current]` to decide whether a newly-requested capture out-ranks the
    // one already pending: a LOWER value means HIGHER precedence. The slot for the cleared/default
    // type (COUNT) holds the lowest precedence so any real request displaces the idle default.
    // Values: ARTIST 0x8202AC00 (seven words), read by StartMugshotCapture @0x82382E18.
    const s32 KAI_MUGSHOT_PRIORITIES[GameStateModuleIO::E_IMAGE_TYPE_COUNT + 1] =
    {
        1,  // E_IMAGE_TYPE_FREEBURN_MUGSHOT        (0)
        1,  // E_IMAGE_TYPE_MUGSHOT                 (1)
        2,  // E_IMAGE_TYPE_PAYBACK_MUGSHOT         (2)
        2,  // E_IMAGE_TYPE_ROAD_RULE_TIME_MUGSHOT  (3)
        2,  // E_IMAGE_TYPE_ROAD_RULE_CRASH_MUGSHOT (4)
        0,  // E_IMAGE_TYPE_VICTORY_MUGSHOT         (5)
        1000,  // E_IMAGE_TYPE_COUNT                   (6) -- lowest precedence (cleared/default slot)
    };

    // --- FSM timing constants (declared at this TU's scope) -------------------------------
    // Console float immediates; the exact constants the FSM compares its timers against.
    const f32 KF_WAIT_MUGSHOT_DURATION                = 0.2f;
    const f32 KF_WAIT_PAYBACK_MUGSHOT_DURATION        = 3.0f;
    const f32 KF_CAPTURE_YOUR_MUGSHOT_DURATION        = 2.3f;
    const f32 KF_CAPTURE_YOUR_VICTORY_MUGSHOT_DURATION = 4.8000002f;
    const f32 KF_SHOW_YOUR_MUGSHOT_DURATION           = 2.3f;
    const f32 KF_SHOW_THEIR_MUGSHOT_DURATION          = 4.0f;       // (show machine timeout)
    const f32 KF_CAPTURE_THEIR_MUGSHOT_TIMEOUT_DURATION = 10.0f;
    // The two GameAction event types + their 32/16-byte payload sizes (console AddEvent immediates).
    const s32 KI_GAME_ACTION_START_MUGSHOT = 213;  // 0xD5
    const s32 KI_GAME_ACTION_ABORT_MUGSHOT = 214;  // 0xD6

    // The "begin capture/show a mugshot" GameAction payload (type 213, 32 bytes). Byte image matches
    // the stack record the console builds before AddEvent. The state/index word at +0x10 carries either
    // 0 (StartMugshotCapture queue), or the FSM-stage tag (1/3/5) the step handlers stamp.
    struct StartMugshotGameAction
    {
        CgsID                         mImageId;          // +0x00 (mRoadRuleMugshotBeatenRoadID)
        ::EActiveRaceCarIndex         meShowRaceCar;     // +0x08
        ::EActiveRaceCarIndex         mePlayerRaceCar;   // +0x0C
        s32                           miStageTag;        // +0x10
        GameStateModuleIO::EImageType meImageType;       // +0x14
        bool                          mbFlagA;           // +0x18
        bool                          mbBroadcast;       // +0x19
        u8                            maPad[0x20 - 0x1A]; // +0x1A..0x20
    };

    // The "abort an in-flight mugshot capture" GameAction payload (type 214, 16 bytes).
    struct AbortMugshotGameAction
    {
        ::EActiveRaceCarIndex         meAbortedShowRaceCar; // +0x00 (the meMugshotShowRaceCarIndex being abandoned)
        ::EActiveRaceCarIndex         mePlayerRaceCar;      // +0x04
        GameStateModuleIO::EImageType meImageType;          // +0x08
        bool                          mbZero;               // +0x0C
        u8                            maPad[0x10 - 0x0D];    // +0x0D..0x10
    };
    CGS_STATIC_ASSERT((sizeof(StartMugshotGameAction) ==
                  sizeof(GameStateModuleIO::PaybackMugshotAction)), "start-mugshot payload size");
    CGS_STATIC_ASSERT((offsetof(StartMugshotGameAction, mImageId) ==
                  offsetof(GameStateModuleIO::PaybackMugshotAction, mRoadRuleBeatenRoadID) &&
                  offsetof(StartMugshotGameAction, meShowRaceCar) ==
                  offsetof(GameStateModuleIO::PaybackMugshotAction, meTakedownAggressorIndex) &&
                  offsetof(StartMugshotGameAction, mePlayerRaceCar) ==
                  offsetof(GameStateModuleIO::PaybackMugshotAction, meTakedownVictimIndex) &&
                  offsetof(StartMugshotGameAction, miStageTag) ==
                  offsetof(GameStateModuleIO::PaybackMugshotAction, meMugshotResponse) &&
                  offsetof(StartMugshotGameAction, meImageType) ==
                  offsetof(GameStateModuleIO::PaybackMugshotAction, meImageType) &&
                  offsetof(StartMugshotGameAction, mbFlagA) ==
                  offsetof(GameStateModuleIO::PaybackMugshotAction, mbIsTakedownAggressorLocalPlayer) &&
                  offsetof(StartMugshotGameAction, mbBroadcast) ==
                  offsetof(GameStateModuleIO::PaybackMugshotAction, mbMugshotRequiresBroadcast)),
                  "start-mugshot producer bytes match the shared action offsets");
    CGS_STATIC_ASSERT((sizeof(AbortMugshotGameAction) ==
                  sizeof(GameStateModuleIO::AbortMugshotCaptureAction)), "abort-mugshot payload size");
    CGS_STATIC_ASSERT((offsetof(AbortMugshotGameAction, meAbortedShowRaceCar) ==
                  offsetof(GameStateModuleIO::AbortMugshotCaptureAction, meTakedownAggressorIndex) &&
                  offsetof(AbortMugshotGameAction, mePlayerRaceCar) ==
                  offsetof(GameStateModuleIO::AbortMugshotCaptureAction, meTakedownVictimIndex) &&
                  offsetof(AbortMugshotGameAction, meImageType) ==
                  offsetof(GameStateModuleIO::AbortMugshotCaptureAction, meImageType) &&
                  offsetof(AbortMugshotGameAction, mbZero) ==
                  offsetof(GameStateModuleIO::AbortMugshotCaptureAction, mbIsTakedownAggressorLocalPlayer)),
                  "abort-mugshot producer bytes match the shared action offsets");

    // (invented queue cast retired: GameStateModuleIO::GameActionQueue is DWARF BaseGameActionQueue<13312>)






}

// ---------------------------------------------------------------------------
// CameraStatusData::Clear -- console (inlined). Reset to {INVALID, COUNT(4)}.
// ---------------------------------------------------------------------------
void MugshotManager::CameraStatusData::Clear()
{
    meActiveRaceCarIndex = ::E_ACTIVE_RACE_CAR_INDEX_INVALID;
    meCameraStatus       = BrnNetwork::E_CAMERA_STATUS_COUNT;
}

// ---------------------------------------------------------------------------
// Construct. DWARF cpp:86: store the module (PS3 line 97), then ResetState (line 100). ARTIST 0x82363A88 expands
// ResetState (with the road id cleared to 0, 0x82363AAC `std r10,0x40(r3)`).
// ---------------------------------------------------------------------------
void MugshotManager::Construct(GameStateModule* lpGameStateModule)
{
    mpGameStateModule = lpGameStateModule;
    // The condition and the wording of this assert are ours. DWARF has a block here that left no code, and ARTIST expands the function's
    // callees as behind an assert that builds a message and always holds (GameStateModule::Construct 0x82380388 calls this function).
    CGS_ASSERT_STREAM(mpGameStateModule == lpGameStateModule, "Mugshot manager has the wrong game state module " << lpGameStateModule);
    ResetState();
}

// ---------------------------------------------------------------------------
// Prepare and Release are no-ops; ARTIST82375420 inlines Destruct.
// ---------------------------------------------------------------------------
bool MugshotManager::Prepare()  { return true; }
bool MugshotManager::Release()  { return true; }
void MugshotManager::Destruct()
{
    // DWARF cpp:116; the PS3 body is ResetState (line 124) and the module cleared (line 127).
    ResetState();
    mpGameStateModule = 0;
}

// ---------------------------------------------------------------------------
// ResetState. Shared body used by OnRoundStart /
// OnRoundEnd to reset both FSMs and the camera-status cache (round-boundary HIDWORD == 6).
// ---------------------------------------------------------------------------
void MugshotManager::ResetState()
{
    // DWARF cpp:138, local liIndex (cpp:140). The statement order is the PS3 line table's (cpp:142..151: the two timers,
    // the two states, the two race car indices, the two image types, the road id, the paused flag), then the loop that
    // clears each camera status record (cpp:153/155). ARTIST expands it into OnRoundStart (0x82357A70..0x82357AF0),
    // with the road id cleared by a plain 0 store (0x82357AA8 `std r9,0x40(r3)`).
    s32 liIndex;
    mfMugshotCaptureTimer = -1.0f;
    mfMugshotShowTimer = -1.0f;
    meMugshotCaptureState = E_MUGSHOT_CAPTURE_STATE_IDLE;
    meMugshotShowState = E_MUGSHOT_SHOW_STATE_IDLE;
    meMugshotCaptureRaceCarIndex = ::E_ACTIVE_RACE_CAR_INDEX_INVALID;
    meMugshotShowRaceCarIndex = ::E_ACTIVE_RACE_CAR_INDEX_INVALID;
    meCaptureMugshotType = GameStateModuleIO::E_IMAGE_TYPE_COUNT;
    meShowMugshotType = GameStateModuleIO::E_IMAGE_TYPE_COUNT;
    mRoadRuleMugshotBeatenRoadID = 0;
    mbIsAnythingPaused = false;
    for (liIndex = 0; liIndex < 8; ++liIndex)
    {
        maCameraStatusData[liIndex].Clear();
    }
}

// ---------------------------------------------------------------------------
// OnRoundStart. Unconditional full reset.
// ---------------------------------------------------------------------------
void MugshotManager::OnRoundStart()
{
    ResetState();
}

// ---------------------------------------------------------------------------
// OnRoundEnd. Reset only when asked.
// ---------------------------------------------------------------------------
void MugshotManager::OnRoundEnd(bool lbResetState)
{
    if (lbResetState)
    {
        ResetState();
    }
}

// ---------------------------------------------------------------------------
// DoesPlayerHaveACamera. Find the cache slot for the given player
// and report whether they have a working camera (status != 0; status 4 == COUNT asserts).
//
// VERIFIED CONSOLE-FAITHFUL (re-read against the export this wave, instruction by instruction):
// the linear walk of the eight stride-8 records, the bail after eight misses, the COUNT assert on
// the found record's status, and the final "status != NONE" result all match. The gate itself is
// NOT why no mugshot has ever been witnessed.
//
// maCameraStatusData is seeded only by UpdateCameraStatusData, which fills it from the network
// in-game player-status interface and pads every slot past GetNumPlayers() to {INVALID, COUNT}.
// ⚠️ Both of the consumer's capture arms are online-only (online non-lobby, or a free-burn
// lobby), so on an OFFLINE forced takedown the console issues no capture either -- [mugshot]
// silence on an offline run is structural, exactly as [payback] silence is. The witness in the
// consumer says which of the two it was.
// ---------------------------------------------------------------------------
bool MugshotManager::DoesPlayerHaveACamera(::EActiveRaceCarIndex lePlayerRaceCarIndex)
{
    // DWARF cpp:425 / cpp:427: the local liPlayerIndex. The PS3 line table (0x23C9E8..0x23CAA0) has the search loop (cpp:430, compare cpp:432),
    // the COUNT assert (cpp:435) and the NONE test (cpp:436) inside it.
    s32 liPlayerIndex;
    for (liPlayerIndex = 0; liPlayerIndex < 8; ++liPlayerIndex)
    {
        if (maCameraStatusData[liPlayerIndex].meActiveRaceCarIndex == lePlayerRaceCarIndex)
        {
            CGS_ASSERT_AT(maCameraStatusData[liPlayerIndex].meCameraStatus != BrnNetwork::E_CAMERA_STATUS_COUNT,
                          "maCameraStatusData[liPlayerIndex].meCameraStatus != BrnNetwork::E_CAMERA_STATUS_COUNT", CGS_ARTIST_FILE, 435);
            if (maCameraStatusData[liPlayerIndex].meCameraStatus != BrnNetwork::E_CAMERA_STATUS_NONE)
            {
                return true;
            }
            break;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// UpdateCameraStatusData. Copy each network player's active-race-car
// slot + camera status into maCameraStatusData[], padding the tail to {INVALID, COUNT}.
// ---------------------------------------------------------------------------
void MugshotManager::UpdateCameraStatusData(const GameStateModuleIO::PreWorldInputBuffer* lpInput)
{
    CGS_ASSERT_AT(lpInput, "lpInput", CGS_ARTIST_FILE, 461);

    const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusInterface* lpPlayerStatusInterface =
        lpInput->GetPlayerStatusInterface();
    CGS_ASSERT_AT(lpPlayerStatusInterface, "lpPlayerStatusInterface", CGS_ARTIST_FILE, 463);

    // DWARF cpp:457 liPlayerIndex, cpp:458 lpPlayerStatusInterface, and the block local lpPlayerData (cpp:468). The PS3 line
    // table (0x24C8B4..) re-reads the player count in the loop test (cpp:466), takes the record through the header-inline
    // GetPlayerStatusData (whose own two index asserts ARTIST fires at header lines 0x100 / 0x101) and copies the two fields
    // (cpp:474 / 475); the second loop (cpp:479) clears each remaining record (cpp:481).
    s32 liPlayerIndex;
    for (liPlayerIndex = 0; liPlayerIndex < lpPlayerStatusInterface->GetNumPlayers(); ++liPlayerIndex)
    {
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpPlayerData =
            lpPlayerStatusInterface->GetPlayerStatusData(liPlayerIndex);
        maCameraStatusData[liPlayerIndex].meActiveRaceCarIndex =
            (::EActiveRaceCarIndex)lpPlayerData->meActiveRaceCarIndex;
        maCameraStatusData[liPlayerIndex].meCameraStatus       = lpPlayerData->meCameraStatus;
    }

    for (; liPlayerIndex < 8; ++liPlayerIndex)
    {
        maCameraStatusData[liPlayerIndex].Clear();
    }
}

// ---------------------------------------------------------------------------
// StartMugshotCapture. Arbitrate which FSM the local player drives for a
// newly-requested capture of mugshot type leMugshotTypeToCapture and queue the GameActions.
// ---------------------------------------------------------------------------
void MugshotManager::StartMugshotCapture(GameStateModuleIO::OutputBuffer* lpOutput,
                                         GameStateModuleIO::EImageType leMugshotTypeToCapture,
                                         ::EActiveRaceCarIndex leMugshotShowRaceCarIndex,
                                         ::EActiveRaceCarIndex leMugshotCaptureRaceCarIndex,
                                         bool lbMugshotRequiresBroadcast)
{
    // DWARF cpp:204 / :205 / :206 and cpp:242. The statement lines are the PS3 line table's (0x2A7BD0..0x2A8160); the
    // payload fields follow the same table (cpp:282..287) and ARTIST's stores (0x82383048..0x82383064).
    ::EActiveRaceCarIndex leImageCaptureRaceCarIndex;
    ::EActiveRaceCarIndex leImageShowRaceCarIndex;
    GameStateModuleIO::PaybackMugshotAction lMugshotPrepareCaptureAction;

    CGS_ASSERT_AT(mpGameStateModule, "mpGameStateModule", CGS_ARTIST_FILE, 209);
    CGS_ASSERT_AT(mpGameStateModule->GetModeManager(), "mpGameStateModule->GetModeManager()", CGS_ARTIST_FILE, 210);

    // Nothing starts while paused, nor in a post-event state unless it is the victory mugshot (cpp:211).
    if (!mbIsAnythingPaused
        && (!mpGameStateModule->GetModeManager()->IsInPostEvent()
            || leMugshotTypeToCapture == GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT))
    {
        if (lbMugshotRequiresBroadcast)
        {
            leImageCaptureRaceCarIndex = leMugshotShowRaceCarIndex;
            leImageShowRaceCarIndex    = leMugshotCaptureRaceCarIndex;
        }
        else
        {
            leImageCaptureRaceCarIndex = leMugshotCaptureRaceCarIndex;
            leImageShowRaceCarIndex    = leMugshotShowRaceCarIndex;
        }

        if (mpGameStateModule->GetPlayerActiveRaceCarIndex() == leMugshotCaptureRaceCarIndex)
        {
            // The local player is the capture car: drive the capture FSM if the new request out-ranks any
            // capture already pending (cpp:237).
            if (KAI_MUGSHOT_PRIORITIES[leMugshotTypeToCapture] < KAI_MUGSHOT_PRIORITIES[meCaptureMugshotType])
            {
                if (meMugshotCaptureState != E_MUGSHOT_CAPTURE_STATE_IDLE)
                {
                    // Abort the capture already in flight before starting the new one (cpp:242..253).
                    GameStateModuleIO::AbortMugshotCaptureAction lAbortMugshotAction;
                    lAbortMugshotAction.meTakedownAggressorIndex         = meMugshotShowRaceCarIndex;
                    lAbortMugshotAction.meTakedownVictimIndex            = mpGameStateModule->GetPlayerActiveRaceCarIndex();
                    lAbortMugshotAction.meImageType                      = meCaptureMugshotType;
                    lAbortMugshotAction.mbIsTakedownAggressorLocalPlayer = false;

                    CGS_ASSERT_AT(lpOutput, "lpOutput", CGS_ARTIST_FILE, 251);
                    CGS_ASSERT_AT(lpOutput->GetGameActionQueue(), "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 252);
                    lpOutput->GetGameActionQueue()->AddGameAction(lAbortMugshotAction);
                }

                meMugshotShowRaceCarIndex = leImageShowRaceCarIndex;
                meCaptureMugshotType      = leMugshotTypeToCapture;
                ChangeState(E_MUGSHOT_CAPTURE_STATE_PREPARE_FOR_CAPTURE);
            }
        }
        else if (mpGameStateModule->GetPlayerActiveRaceCarIndex() == leMugshotShowRaceCarIndex)
        {
            // The local player is the show car: drive the show FSM, only while both machines are idle (cpp:266).
            if (meMugshotShowState != E_MUGSHOT_SHOW_STATE_IDLE
                || meMugshotCaptureState != E_MUGSHOT_CAPTURE_STATE_IDLE)
            {
                return;
            }
            meMugshotCaptureRaceCarIndex = leImageCaptureRaceCarIndex;
            meShowMugshotType            = leMugshotTypeToCapture;
            ChangeState(E_MUGSHOT_SHOW_STATE_PREPARE_TO_CAPTURE_THEIR_MUGSHOT);
        }

        // Broadcast the "prepare capture" action (cpp:282..292): the payload's +0x08 word is the show-resolved car and
        // the +0x0C word the capture-resolved car.
        lMugshotPrepareCaptureAction.meMugshotResponse                = GameStateModuleIO::E_MUGSHOT_RESPONSE_PREPARE_CAPTURE;
        lMugshotPrepareCaptureAction.meTakedownAggressorIndex         = leImageShowRaceCarIndex;
        lMugshotPrepareCaptureAction.meTakedownVictimIndex            = leImageCaptureRaceCarIndex;
        lMugshotPrepareCaptureAction.meImageType                      = leMugshotTypeToCapture;
        lMugshotPrepareCaptureAction.mbIsTakedownAggressorLocalPlayer = false;
        lMugshotPrepareCaptureAction.mbMugshotRequiresBroadcast       = lbMugshotRequiresBroadcast;
        lMugshotPrepareCaptureAction.mRoadRuleBeatenRoadID            = mRoadRuleMugshotBeatenRoadID;

        CGS_ASSERT_AT(lpOutput, "lpOutput", CGS_ARTIST_FILE, 290);
        CGS_ASSERT_AT(lpOutput->GetGameActionQueue(), "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 291);
        lpOutput->GetGameActionQueue()->AddGameAction(lMugshotPrepareCaptureAction);
    }
}

// ---------------------------------------------------------------------------
// ProcessTakedownEvents. For each frame takedown the local player is
// the victim of (and has a camera for), start a payback mugshot capture.
// ---------------------------------------------------------------------------
void MugshotManager::ProcessTakedownEvents(const GameStateModuleIO::PreWorldInputBuffer* /*lpInput*/,
                                           GameStateModuleIO::OutputBuffer* lpOutput,
                                           const CgsModule::EventQueue<TakedownEvent, 8>* lpTakedownEventQueue,
                                           GameStateModuleIO::EGameModeType leGameModeType)
{
    // DWARF cpp:310 lTakedownEvent (a copy, 40 bytes: ARTIST 0x82383138..0x82383158), cpp:311 liIndex, and the two block
    // locals cpp:315 / :316. The PS3 line table (0x2A8E24..) re-reads the queue length in the loop test (cpp:313).
    TakedownEvent lTakedownEvent;
    s32 liIndex;
    for (liIndex = 0; liIndex < lpTakedownEventQueue->GetLength(); ++liIndex)
    {
        lTakedownEvent = lpTakedownEventQueue->GetEvent(liIndex);
        const EActiveRaceCarIndex leTakedownAggressorRaceCarIndex = lTakedownEvent.meAggressorIndex;
        const EActiveRaceCarIndex leTakedownVictimRaceCarIndex    = lTakedownEvent.meVictimIndex;

        CGS_ASSERT_AT(leTakedownAggressorRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID,
                   "leTakedownAggressorRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID", CGS_ARTIST_FILE, 325);
        CGS_ASSERT_AT(leTakedownAggressorRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0
                   && leTakedownAggressorRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leTakedownAggressorRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0 && leTakedownAggressorRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 327);
        CGS_ASSERT_AT(leTakedownVictimRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID,
                   "leTakedownVictimRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID", CGS_ARTIST_FILE, 328);
        CGS_ASSERT_AT(leTakedownVictimRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0
                   && leTakedownVictimRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leTakedownVictimRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0 && leTakedownVictimRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 330);

        CGS_ASSERT_AT(mpGameStateModule, "mpGameStateModule", CGS_ARTIST_FILE, 333);

        // Only react when the local player is the aggressor or the victim (cpp:334).
        if (mpGameStateModule->GetPlayerActiveRaceCarIndex() == leTakedownAggressorRaceCarIndex
            || mpGameStateModule->GetPlayerActiveRaceCarIndex() == leTakedownVictimRaceCarIndex)
        {
            // The VICTIM's camera, not the player's (cpp:338): the gate walks maCameraStatusData for the victim's record.
            if (DoesPlayerHaveACamera(leTakedownVictimRaceCarIndex))
            {
                // Online non-lobby takedowns capture the full mugshot (cpp:341..348), free-burn-lobby ones the
                // free-burn mugshot (cpp:350..356); the broadcast flag is false at both sites, and the offline
                // case starts nothing.
                if (mpGameStateModule->IsOnlineGameMode() && !GameStateModuleIO::IsOnlineFreeBurnLobby(leGameModeType))
                {
                    StartMugshotCapture(lpOutput, GameStateModuleIO::E_IMAGE_TYPE_MUGSHOT,
                                        leTakedownAggressorRaceCarIndex, leTakedownVictimRaceCarIndex, false);
                }
                else if (GameStateModuleIO::IsOnlineFreeBurnLobby(leGameModeType))
                {
                    StartMugshotCapture(lpOutput, GameStateModuleIO::E_IMAGE_TYPE_FREEBURN_MUGSHOT,
                                        leTakedownAggressorRaceCarIndex, leTakedownVictimRaceCarIndex, false);
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
// CheckForSuccessfulPayback. Scan the network dirty-trick queue for a
// completed payback (status 4, the victim crashed) the local player pulled off, and start a
// payback mugshot of the victim.
//
// The queue is the NetworkToGameStateInterface's dirty-trick queue (console +0x2268 of the
// interface). Per record the console tests, in order: status == 4, aggressor == the local player,
// and DoesPlayerHaveACamera(local player); then StartMugshotCapture(lpOutput,
// E_IMAGE_TYPE_PAYBACK_MUGSHOT, victim, local player, false). The local player index is fetched
// afresh for each of the three uses, and the loop re-reads the queue length every pass.
// ---------------------------------------------------------------------------
void MugshotManager::CheckForSuccessfulPayback(const GameStateModuleIO::PreWorldInputBuffer* lpInput,
                                               GameStateModuleIO::OutputBuffer* lpOutput)
{
    CGS_ASSERT_AT(lpInput, "lpInput", CGS_ARTIST_FILE, 378);
    CGS_ASSERT_AT(lpInput->GetNetworkToGameStateInterface(),
               "lpInput->GetNetworkToGameStateInterface()", CGS_ARTIST_FILE, 379);
    CGS_ASSERT_AT(lpInput->GetNetworkToGameStateInterface()->GetDirtyTrickQueue(),
               "lpInput->GetNetworkToGameStateInterface()->GetDirtyTrickQueue()", CGS_ARTIST_FILE, 380);

    const GameStateModuleIO::NetworkToGameStateInterface::DirtyTrickQueue* lpDirtyTrickQueue =
        lpInput->GetNetworkToGameStateInterface()->GetDirtyTrickQueue();

    for (s32 liIndex = 0; liIndex < lpDirtyTrickQueue->GetLength(); ++liIndex)
    {
        const BrnNetwork::BrnNetworkModuleIO::DirtyTrickEvent lEvent = lpDirtyTrickQueue->GetEvent(liIndex);

        if (static_cast<s32>(lEvent.meDirtyTrickStatus) != 4)
        {
            continue;
        }
        if (mpGameStateModule->GetPlayerActiveRaceCarIndex() != lEvent.meAggressorActiveRaceCarIndex)
        {
            continue;
        }
        if (!DoesPlayerHaveACamera(mpGameStateModule->GetPlayerActiveRaceCarIndex()))
        {
            continue;
        }

        StartMugshotCapture(lpOutput, GameStateModuleIO::E_IMAGE_TYPE_PAYBACK_MUGSHOT,
                            lEvent.meVictimActiveRaceCarIndex,
                            mpGameStateModule->GetPlayerActiveRaceCarIndex(), false);
    }
}

// ---------------------------------------------------------------------------
// HandlePreparingForMugshotCapture -- (capture FSM, state 1).
// Wait out the prepare delay (longer for the payback type), then advance to CAPTURE.
// ---------------------------------------------------------------------------
void MugshotManager::HandlePreparingForMugshotCapture()
{
    // DWARF cpp:596 declares no local. The PS3 line table (0x23CAA4..0x23CAE4) has the payback type's wait test (cpp:599..602)
    // and the other types' (cpp:604..607), each ending in the ChangeState call (cpp:1009, expanded by ARTIST).
    // ARTIST 0x82363C48..0x82363C74 re-tests the type (`cmpwi 2 ; beqlr` at 0x82363C5C) before the second duration, so the
    // second test names the other types explicitly.
    if (meCaptureMugshotType == GameStateModuleIO::E_IMAGE_TYPE_PAYBACK_MUGSHOT
        && mfMugshotCaptureTimer >= KF_WAIT_PAYBACK_MUGSHOT_DURATION)
    {
        ChangeState(E_MUGSHOT_CAPTURE_STATE_CAPTURE_YOUR_MUGSHOT);
    }
    else if (meCaptureMugshotType != GameStateModuleIO::E_IMAGE_TYPE_PAYBACK_MUGSHOT
             && mfMugshotCaptureTimer >= KF_WAIT_MUGSHOT_DURATION)
    {
        ChangeState(E_MUGSHOT_CAPTURE_STATE_CAPTURE_YOUR_MUGSHOT);
    }
}

// ---------------------------------------------------------------------------
// HandleCapturingMugshot -- (capture FSM, state 2).
// On the first frame (timer just reset to 0) queue the capture action; thereafter wait out the
// per-type capture duration then advance to TAKE.
// ---------------------------------------------------------------------------
void MugshotManager::HandleCapturingMugshot(GameStateModuleIO::OutputBuffer* lpOutput)
{
    if (mfMugshotCaptureTimer == 0.0f)
    {
        // DWARF cpp:624 lMugshotAction; AddGameAction (BrnGameActions.h:501) inlined.
        GameStateModuleIO::PaybackMugshotAction lMugshotAction;
        lMugshotAction.meTakedownAggressorIndex         = meMugshotShowRaceCarIndex;
        lMugshotAction.meMugshotResponse                = GameStateModuleIO::E_MUGSHOT_RESPONSE_CAPTURE;
        lMugshotAction.meTakedownVictimIndex            = mpGameStateModule->GetPlayerActiveRaceCarIndex();
        lMugshotAction.mRoadRuleBeatenRoadID            = mRoadRuleMugshotBeatenRoadID;
        lMugshotAction.meImageType                      = meCaptureMugshotType;
        lMugshotAction.mbIsTakedownAggressorLocalPlayer = false;
        lMugshotAction.mbMugshotRequiresBroadcast       = (meCaptureMugshotType == GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT);

        CGS_ASSERT_AT(lpOutput, "lpOutput", CGS_ARTIST_FILE, 636);
        CGS_ASSERT_AT(lpOutput->GetGameActionQueue(), "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 637);
        lpOutput->GetGameActionQueue()->AddGameAction(lMugshotAction);
    }
    // PS3 :643 / :645 / :652 / :654: the type picks one of two complete tests (PS3 0x2A9374 merges the two
    // ChangeState calls into one, ARTIST 0x82383524..0x82383540 the two duration loads into one compare).
    else if (meCaptureMugshotType == GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT)
    {
        if (mfMugshotCaptureTimer >= KF_CAPTURE_YOUR_VICTORY_MUGSHOT_DURATION)
        {
            ChangeState(E_MUGSHOT_CAPTURE_STATE_TAKE_MUGSHOT);   // DWARF cpp:1009, expanded by ARTIST
        }
    }
    else if (mfMugshotCaptureTimer >= KF_CAPTURE_YOUR_MUGSHOT_DURATION)
    {
        ChangeState(E_MUGSHOT_CAPTURE_STATE_TAKE_MUGSHOT);
    }
}

// ---------------------------------------------------------------------------
// HandleTakingMugshot -- (capture FSM, state 3) @0x82383578 (496 B).
// On the first frame (timer just reset to 0) queue the "take" action; once the show-your-mugshot
// duration has elapsed and the local player is not crashing, queue the "stop my mugshot" action and
// return the capture machine to IDLE. The third parameter is not read (ARTIST never touches r6).
// ---------------------------------------------------------------------------
void MugshotManager::HandleTakingMugshot(GameStateModuleIO::OutputBuffer* lpOutput,
                                         const BrnPhysics::Vehicle::VehicleOutputInterface* lpVehicleOutputInterface,
                                         GameStateModuleIO::EGameModeType /*leGameModeType*/)
{
    if (mfMugshotCaptureTimer == 0.0f)
    {
        // DWARF cpp:675 lMugshotAction; AddGameAction (BrnGameActions.h:501) inlined. ARTIST stores
        // the show car at +0x08 and the local player at +0x0C, the response at +0x10 (2 == TAKE).
        GameStateModuleIO::PaybackMugshotAction lMugshotAction;
        lMugshotAction.meTakedownAggressorIndex         = meMugshotShowRaceCarIndex;
        lMugshotAction.meMugshotResponse                = GameStateModuleIO::E_MUGSHOT_RESPONSE_TAKE;
        lMugshotAction.meTakedownVictimIndex            = mpGameStateModule->GetPlayerActiveRaceCarIndex();
        lMugshotAction.mRoadRuleBeatenRoadID            = mRoadRuleMugshotBeatenRoadID;
        lMugshotAction.meImageType                      = meCaptureMugshotType;
        lMugshotAction.mbIsTakedownAggressorLocalPlayer = false;
        lMugshotAction.mbMugshotRequiresBroadcast       = (meCaptureMugshotType == GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT);

        CGS_ASSERT_AT(lpOutput, "lpOutput", CGS_ARTIST_FILE, 687);
        CGS_ASSERT_AT(lpOutput->GetGameActionQueue(), "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 688);
        lpOutput->GetGameActionQueue()->AddGameAction(lMugshotAction);
    }
    else if (mfMugshotCaptureTimer >= KF_SHOW_YOUR_MUGSHOT_DURATION)
    {
        // DWARF cpp:694 lCrashingRaceCarInterface; the stop action is built only while the local
        // player's car is not crashing.
        BrnPhysics::Vehicle::CrashingRaceCarInterface lCrashingRaceCarInterface;
        lCrashingRaceCarInterface.SetFromVehicleOutputInterface(lpVehicleOutputInterface);
        if (!lCrashingRaceCarInterface.IsCrashing(mpGameStateModule->GetPlayerActiveRaceCarIndex()))
        {
            // DWARF cpp:701 lMugshotAction (response 4 == STOP_MY_MUGSHOT).
            GameStateModuleIO::PaybackMugshotAction lMugshotAction;
            lMugshotAction.meTakedownAggressorIndex         = meMugshotShowRaceCarIndex;
            lMugshotAction.meMugshotResponse                = GameStateModuleIO::E_MUGSHOT_RESPONSE_STOP_MY_MUGSHOT;
            lMugshotAction.meTakedownVictimIndex            = mpGameStateModule->GetPlayerActiveRaceCarIndex();
            lMugshotAction.mRoadRuleBeatenRoadID            = mRoadRuleMugshotBeatenRoadID;
            lMugshotAction.meImageType                      = meCaptureMugshotType;
            lMugshotAction.mbIsTakedownAggressorLocalPlayer = false;
            lMugshotAction.mbMugshotRequiresBroadcast       = (meCaptureMugshotType == GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT);

            CGS_ASSERT_AT(lpOutput, "lpOutput", CGS_ARTIST_FILE, 713);
            CGS_ASSERT_AT(lpOutput->GetGameActionQueue(), "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 714);
            lpOutput->GetGameActionQueue()->AddGameAction(lMugshotAction);

            // DWARF cpp:1009 ChangeState (PS3 line 725 of this function), then the type (726) and the road id (727).
            ChangeState(E_MUGSHOT_CAPTURE_STATE_IDLE);
            meCaptureMugshotType         = GameStateModuleIO::E_IMAGE_TYPE_COUNT;
            mRoadRuleMugshotBeatenRoadID = 0;
        }
    }
}

// ---------------------------------------------------------------------------
// HandlePreparingToCaptureTheirMugshot -- console-inlined (show FSM, state 1). The Update switch's
// case-1 handler is inlined directly (wait KF_WAIT_MUGSHOT_DURATION then advance to CAPTURE), so
// there is no separate body; the transition lives in Update. Declared for completeness.
// ---------------------------------------------------------------------------
void MugshotManager::HandlePreparingToCaptureTheirMugshot()
{
    // DWARF cpp:739; the PS3 body (0x23CAE8..0x23CB00, cpp:742 / 744) waits out the short delay on the show timer, then
    // ChangeState to the capture-their state. ARTIST expands it in Update.
    if (mfMugshotShowTimer >= KF_WAIT_MUGSHOT_DURATION)
    {
        ChangeState(E_MUGSHOT_SHOW_STATE_CAPTURE_THEIR_MUGSHOT);
    }
}

// ---------------------------------------------------------------------------
// HandleCapturingTheirMugshot -- (show FSM, state 2).
// Once the capture-their timeout elapses, queue the capture action and advance to SHOW (resetting
// the show timer, clearing the beaten-road id and the show type).
// ---------------------------------------------------------------------------
void MugshotManager::HandleCapturingTheirMugshot(GameStateModuleIO::OutputBuffer* lpOutput)
{
    if (mfMugshotShowTimer >= KF_CAPTURE_THEIR_MUGSHOT_TIMEOUT_DURATION)
    {
        // DWARF cpp:763 lMugshotAction; AddGameAction (BrnGameActions.h:501) inlined. The local
        // player took this mugshot of the captured car (ARTIST stores the player index at +0x08).
        GameStateModuleIO::PaybackMugshotAction lMugshotAction;
        lMugshotAction.meMugshotResponse                = GameStateModuleIO::E_MUGSHOT_RESPONSE_STOP_THEIR_MUGSHOT;
        lMugshotAction.meTakedownAggressorIndex         = mpGameStateModule->GetPlayerActiveRaceCarIndex();
        lMugshotAction.meTakedownVictimIndex            = meMugshotCaptureRaceCarIndex;
        lMugshotAction.meImageType                      = meShowMugshotType;
        lMugshotAction.mbIsTakedownAggressorLocalPlayer = true;
        lMugshotAction.mRoadRuleBeatenRoadID            = mRoadRuleMugshotBeatenRoadID;
        lMugshotAction.mbMugshotRequiresBroadcast       = (meShowMugshotType == GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT);

        CGS_ASSERT_AT(lpOutput, "lpOutput", CGS_ARTIST_FILE, 775);
        CGS_ASSERT_AT(lpOutput->GetGameActionQueue(), "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 776);
        lpOutput->GetGameActionQueue()->AddGameAction(lMugshotAction);

        mfMugshotShowTimer           = -1.0f;
        mRoadRuleMugshotBeatenRoadID = 0;   // ARTIST std of 0 to +0x40 (0x82383858 / 0x82383A2C)
        meShowMugshotType            = GameStateModuleIO::E_IMAGE_TYPE_COUNT;
        meMugshotShowState           = E_MUGSHOT_SHOW_STATE_IDLE;
    }
}

// ---------------------------------------------------------------------------
// HandleShowingTheirMugshot -- (show FSM, state 3).
// On the first frame (timer just reset to 0) queue the show action; once the show duration elapses
// queue the dismiss action and return to IDLE.
// ---------------------------------------------------------------------------
void MugshotManager::HandleShowingTheirMugshot(GameStateModuleIO::OutputBuffer* lpOutput)
{
    if (mfMugshotShowTimer == 0.0f)
    {
        // DWARF cpp:800 lMugshotAction; AddGameAction (BrnGameActions.h:501) inlined. The local
        // player took this mugshot of the captured car (ARTIST stores the player index at +0x08).
        GameStateModuleIO::PaybackMugshotAction lMugshotAction;
        lMugshotAction.meMugshotResponse                = GameStateModuleIO::E_MUGSHOT_RESPONSE_SHOW;
        lMugshotAction.meTakedownAggressorIndex         = mpGameStateModule->GetPlayerActiveRaceCarIndex();
        lMugshotAction.meTakedownVictimIndex            = meMugshotCaptureRaceCarIndex;
        lMugshotAction.meImageType                      = meShowMugshotType;
        lMugshotAction.mbIsTakedownAggressorLocalPlayer = true;
        lMugshotAction.mRoadRuleBeatenRoadID            = mRoadRuleMugshotBeatenRoadID;
        lMugshotAction.mbMugshotRequiresBroadcast       = (meShowMugshotType == GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT);

        CGS_ASSERT_AT(lpOutput, "lpOutput", CGS_ARTIST_FILE, 812);
        CGS_ASSERT_AT(lpOutput->GetGameActionQueue(), "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 813);
        lpOutput->GetGameActionQueue()->AddGameAction(lMugshotAction);
    }
    else if (mfMugshotShowTimer >= KF_SHOW_THEIR_MUGSHOT_DURATION)
    {
        // DWARF cpp:819 lMugshotAction; AddGameAction (BrnGameActions.h:501) inlined. The local
        // player took this mugshot of the captured car (ARTIST stores the player index at +0x08).
        GameStateModuleIO::PaybackMugshotAction lMugshotAction;
        lMugshotAction.meMugshotResponse                = GameStateModuleIO::E_MUGSHOT_RESPONSE_STOP_THEIR_MUGSHOT;
        lMugshotAction.meTakedownAggressorIndex         = mpGameStateModule->GetPlayerActiveRaceCarIndex();
        lMugshotAction.meTakedownVictimIndex            = meMugshotCaptureRaceCarIndex;
        lMugshotAction.meImageType                      = meShowMugshotType;
        lMugshotAction.mbIsTakedownAggressorLocalPlayer = true;
        lMugshotAction.mRoadRuleBeatenRoadID            = mRoadRuleMugshotBeatenRoadID;
        lMugshotAction.mbMugshotRequiresBroadcast       = (meShowMugshotType == GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT);

        CGS_ASSERT_AT(lpOutput, "lpOutput", CGS_ARTIST_FILE, 831);
        CGS_ASSERT_AT(lpOutput->GetGameActionQueue(), "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 832);
        lpOutput->GetGameActionQueue()->AddGameAction(lMugshotAction);

        mfMugshotShowTimer           = -1.0f;
        mRoadRuleMugshotBeatenRoadID = 0;   // ARTIST std of 0 to +0x40 (0x82383858 / 0x82383A2C)
        meShowMugshotType            = GameStateModuleIO::E_IMAGE_TYPE_COUNT;
        meMugshotShowState           = E_MUGSHOT_SHOW_STATE_IDLE;
    }
}

// ---------------------------------------------------------------------------
// Update -- (BrnGameStateModule::PreWorldUpdate). Drive both FSMs.
// ---------------------------------------------------------------------------
void MugshotManager::Update(const GameStateModuleIO::PreWorldInputBuffer* lpInput,
                            GameStateModuleIO::OutputBuffer* lpOutput,
                            const BrnPhysics::Vehicle::VehicleOutputInterface* lpVehicleOutput,
                            const CgsModule::EventQueue<TakedownEvent, 8>* lpTakedownEventQueue,
                            GameStateModuleIO::EGameModeType leGameModeType,
                            bool lbIsAnythingPaused)
{
    // DWARF cpp:498. The PS3 line table (0x2AAC88..) has the paused flag (cpp:506), the three per-frame calls (cpp:509 / 512 /
    // 515), UpdateFSMTimers on the timer interface (cpp:518), the capture switch (cpp:521..549) and the show switch
    // (cpp:555..583), whose default arms are the streamed asserts ARTIST fires at lines 549 and 583.
    mbIsAnythingPaused = lbIsAnythingPaused;

    UpdateCameraStatusData(lpInput);
    ProcessTakedownEvents(lpInput, lpOutput, lpTakedownEventQueue, leGameModeType);
    CheckForSuccessfulPayback(lpInput, lpOutput);
    UpdateFSMTimers(lpInput->GetTimerStatusInterface());

    // ---- capture FSM ----
    switch (meMugshotCaptureState)
    {
        case E_MUGSHOT_CAPTURE_STATE_IDLE:
            break;
        case E_MUGSHOT_CAPTURE_STATE_PREPARE_FOR_CAPTURE:
            HandlePreparingForMugshotCapture();
            break;
        case E_MUGSHOT_CAPTURE_STATE_CAPTURE_YOUR_MUGSHOT:
            HandleCapturingMugshot(lpOutput);
            break;
        case E_MUGSHOT_CAPTURE_STATE_TAKE_MUGSHOT:
            HandleTakingMugshot(lpOutput, lpVehicleOutput, leGameModeType);
            break;
        default:
            CGS_FAIL_STREAM_AT("Unknown mugshot capture state: " << meMugshotCaptureState, CGS_ARTIST_FILE, 549);
            break;
    }

    // ---- show FSM ----
    switch (meMugshotShowState)
    {
        case E_MUGSHOT_SHOW_STATE_IDLE:
            break;
        case E_MUGSHOT_SHOW_STATE_PREPARE_TO_CAPTURE_THEIR_MUGSHOT:
            HandlePreparingToCaptureTheirMugshot();
            break;
        case E_MUGSHOT_SHOW_STATE_CAPTURE_THEIR_MUGSHOT:
            HandleCapturingTheirMugshot(lpOutput);
            break;
        case E_MUGSHOT_SHOW_STATE_SHOW_THEIR_MUGSHOT:
            HandleShowingTheirMugshot(lpOutput);
            break;
        default:
            CGS_FAIL_STREAM_AT("Unknown mugshot victim state: " << meMugshotShowState, CGS_ARTIST_FILE, 583);
            break;
    }
}

// ---------------------------------------------------------------------------
// ProcessImageReceivedEvent. A remote player's mugshot arrived: if we are not
// already showing one (and not in a blocked post-event-camera state), latch it and arm the show FSM.
// ---------------------------------------------------------------------------
void MugshotManager::ProcessImageReceivedEvent(const OnlineImageReceivedEvent* lpImageReceivedEvent)
{
    CGS_ASSERT_AT(lpImageReceivedEvent, "lpImageReceivedEvent", CGS_ARTIST_FILE, 853);
    CGS_ASSERT_AT(mpGameStateModule, "mpGameStateModule", CGS_ARTIST_FILE, 854);
    CGS_ASSERT_AT(mpGameStateModule->GetModeManager(), "mpGameStateModule->GetModeManager()", CGS_ARTIST_FILE, 855);

    // DWARF cpp:851 declares no local. ARTIST 0x82363D20..0x82363D80 proceeds when the show FSM is idle, or is in the
    // capture-their state and the mode is not in a post-event state (ModeManager::IsInPostEvent, header-inline), then
    // takes the image type through five equality tests (0x82363D84..0x82363DA8) where the PS3 build folds them into
    // one range compare (cpp:863); the stores follow the PS3 lines 870..873.
    if (meMugshotShowState == E_MUGSHOT_SHOW_STATE_IDLE
        || (meMugshotShowState == E_MUGSHOT_SHOW_STATE_CAPTURE_THEIR_MUGSHOT
            && !mpGameStateModule->GetModeManager()->IsInPostEvent()))
    {
        if (lpImageReceivedEvent->meImageType == GameStateModuleIO::E_IMAGE_TYPE_FREEBURN_MUGSHOT
            || lpImageReceivedEvent->meImageType == GameStateModuleIO::E_IMAGE_TYPE_MUGSHOT
            || lpImageReceivedEvent->meImageType == GameStateModuleIO::E_IMAGE_TYPE_PAYBACK_MUGSHOT
            || lpImageReceivedEvent->meImageType == GameStateModuleIO::E_IMAGE_TYPE_ROAD_RULE_TIME_MUGSHOT
            || lpImageReceivedEvent->meImageType == GameStateModuleIO::E_IMAGE_TYPE_ROAD_RULE_CRASH_MUGSHOT)
        {
            meShowMugshotType            = lpImageReceivedEvent->meImageType;
            meMugshotCaptureRaceCarIndex = (::EActiveRaceCarIndex)lpImageReceivedEvent->miCaptureCarWord;
            mRoadRuleMugshotBeatenRoadID = lpImageReceivedEvent->mImageId;
            ChangeState(E_MUGSHOT_SHOW_STATE_SHOW_THEIR_MUGSHOT);
        }
    }
}

// ---------------------------------------------------------------------------
// ProcessBeatenRoadRuleEvent. A road rule was beaten by lBeatenPlayerRaceCarIndex:
// if the local player has a camera, latch the beaten road id and start the road-rule mugshot (crash
// vs time variant chosen by leScoreType: non-zero score -> time mugshot (3), zero -> crash (4)).
// ---------------------------------------------------------------------------
void MugshotManager::ProcessBeatenRoadRuleEvent(GameStateModuleIO::OutputBuffer* lpOutput,
                                                ::EActiveRaceCarIndex lBeatenPlayerRaceCarIndex,
                                                CgsID lBeatenRoadID,
                                                s32 leScoreType)
{
    if (DoesPlayerHaveACamera(mpGameStateModule->GetPlayerActiveRaceCarIndex()))
    {
        // DWARF cpp:922 leImageType (PS3 cpp:925 chooses it, cpp:935 latches the road id, cpp:941 starts the capture). ARTIST
        // 0x82383A80..0x82383A98 stores the road id first and tests the score type with the constant on the left
        // (`addi r11,r27,0 ; cntlzw`): a zero type is the time mugshot, any other the crash mugshot.
        mRoadRuleMugshotBeatenRoadID = lBeatenRoadID;
        GameStateModuleIO::EImageType leImageType;
        if (0 == leScoreType)
            leImageType = GameStateModuleIO::E_IMAGE_TYPE_ROAD_RULE_TIME_MUGSHOT;
        else
            leImageType = GameStateModuleIO::E_IMAGE_TYPE_ROAD_RULE_CRASH_MUGSHOT;
        StartMugshotCapture(lpOutput, leImageType, lBeatenPlayerRaceCarIndex,
                            mpGameStateModule->GetPlayerActiveRaceCarIndex(), false);
    }
}

// ---------------------------------------------------------------------------
// ProcessOnlineWin. The local player won an online event:
// start a victory mugshot of themselves (show == capture == the local player).
// ---------------------------------------------------------------------------
void MugshotManager::ProcessOnlineWin(GameStateModuleIO::OutputBuffer* lpOutput)
{
    // ARTIST 0x82383AE4..0x82383B24 (PS3 cpp:957 / cpp:964): the camera test on the local player, then the victory capture
    // with no show car (-1), the local player as the capture car and the broadcast flag set.
    if (DoesPlayerHaveACamera(mpGameStateModule->GetPlayerActiveRaceCarIndex()))
    {
        StartMugshotCapture(lpOutput, GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT,
                            ::E_ACTIVE_RACE_CAR_INDEX_INVALID,
                            mpGameStateModule->GetPlayerActiveRaceCarIndex(), true);
    }
}

// ---------------------------------------------------------------------------
// ProcessAbortCaptureEvent. The image layer aborted an in-flight capture:
// reset whichever FSM (capture if mbAbortCaptureMachine, else show) back to IDLE.
// ---------------------------------------------------------------------------
void MugshotManager::ProcessAbortCaptureEvent(const OnlineImageCaptureAbortedEvent* lpAbortEvent)
{
    CGS_ASSERT_AT(lpAbortEvent, "lpAbortEvent", CGS_ARTIST_FILE, 889);

    // ARTIST 0x82363E30..0x82363E64: both arms expand ChangeState (DWARF cpp:1009 / cpp:1023: the timer reset, then the
    // state); the capture arm clears the beaten road id with a plain 0 store (0x82363E48 `std r10,0x40(r31)`).
    if (lpAbortEvent->mbAbortCaptureMachine)
    {
        ChangeState(E_MUGSHOT_CAPTURE_STATE_IDLE);
        meCaptureMugshotType         = GameStateModuleIO::E_IMAGE_TYPE_COUNT;
        mRoadRuleMugshotBeatenRoadID = 0;
    }
    else
    {
        ChangeState(E_MUGSHOT_SHOW_STATE_IDLE);
        meShowMugshotType  = GameStateModuleIO::E_IMAGE_TYPE_COUNT;
    }
}

// ---------------------------------------------------------------------------
// ChangeState / UpdateFSMTimers -- console-inlined helpers (declared in the home). The console inlines
// the state writes / timer advance at each call site (see Update / StartMugshotCapture), so no
// out-of-line bodies were emitted; de-inlined definitions provided for the named declarations.
// ---------------------------------------------------------------------------
void MugshotManager::ChangeState(EMugshotCaptureState leNewCaptureState)
{
    // DWARF BrnMugshotManager.cpp:1009. The PS3 body (0x23C910..0x23C918) resets the capture timer (line 1011)
    // and then writes the state (line 1012); ARTIST expands it at every caller.
    mfMugshotCaptureTimer = -1.0f;
    meMugshotCaptureState = leNewCaptureState;
}

void MugshotManager::ChangeState(EMugshotShowState leNewShowState)
{
    // DWARF BrnMugshotManager.cpp:1023; PS3 0x23C920..0x23C928: the show timer (line 1025), then the state (1026).
    mfMugshotShowTimer = -1.0f;
    meMugshotShowState = leNewShowState;
}

void MugshotManager::UpdateFSMTimers(const GameStateModuleIO::TimerStatusInterface* lpTimerStatusInterface)
{
    // DWARF cpp:1037 lists no local: the PS3 lines (cpp:1039..1054) add the game timer's current step at each timer.
    if (mfMugshotShowTimer == -1.0f)
        mfMugshotShowTimer = 0.0f;
    else
        mfMugshotShowTimer += lpTimerStatusInterface->GetGameTimerStatus()->GetCurrentTimeStep();
    if (mfMugshotCaptureTimer == -1.0f)
        mfMugshotCaptureTimer = 0.0f;
    else
        mfMugshotCaptureTimer += lpTimerStatusInterface->GetGameTimerStatus()->GetCurrentTimeStep();
}

} // namespace BrnGameState

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNNETWORKMODULEINGAMEPLAYERSTATUSINTERFACE_FILE
