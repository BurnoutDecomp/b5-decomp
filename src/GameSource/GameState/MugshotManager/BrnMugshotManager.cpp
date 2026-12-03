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
namespace
{
    // --- KAI_MUGSHOT_PRIORITIES (declared in the home header as `extern int32_t[]`) ---------
    // Indexed by GameStateModuleIO::EImageType (0..6, the default meCaptureMugshotType == COUNT(6)
    // is a valid index). StartMugshotCapture only ever uses these for the RELATIVE comparison
    // `priority[new] < priority[current]` to decide whether a newly-requested capture out-ranks the
    // one already pending: a LOWER value means HIGHER precedence. The slot for the cleared/default
    // type (COUNT) holds the lowest precedence so any real request displaces the idle default.
    // FLAG(values-unverified): the table's raw words are not separately exported from the binary;
    // the ORDERING below is reconstructed from the override behaviour (victory > road-rule >
    // payback > mugshot > freeburn, count last). Adjust the literal values if the data export
    // attests otherwise -- only their relative order is load-bearing.
    const s32 KAI_MUGSHOT_PRIORITIES[GameStateModuleIO::E_IMAGE_TYPE_COUNT + 1] =
    {
        5,  // E_IMAGE_TYPE_FREEBURN_MUGSHOT        (0)
        4,  // E_IMAGE_TYPE_MUGSHOT                 (1)
        3,  // E_IMAGE_TYPE_PAYBACK_MUGSHOT         (2)
        2,  // E_IMAGE_TYPE_ROAD_RULE_TIME_MUGSHOT  (3)
        2,  // E_IMAGE_TYPE_ROAD_RULE_CRASH_MUGSHOT (4)
        1,  // E_IMAGE_TYPE_VICTORY_MUGSHOT         (5)
        6,  // E_IMAGE_TYPE_COUNT                   (6) -- lowest precedence (cleared/default slot)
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
// Construct. Seed every member to its cleared value.
// ---------------------------------------------------------------------------
void MugshotManager::Construct(GameStateModule* lpGameStateModule)
{
    mpGameStateModule           = lpGameStateModule;          // this+0x68
    meMugshotCaptureState       = E_MUGSHOT_CAPTURE_STATE_IDLE; // this+0x58 (0)
    meMugshotShowState          = E_MUGSHOT_SHOW_STATE_IDLE;    // this+0x5C (0)
    // this+0x40: CgsID seeded to the id whose high word is 8 and whose low word is 0.
    mRoadRuleMugshotBeatenRoadID = (static_cast<u64>(8) << 32);
    mfMugshotCaptureTimer       = -1.0f;                      // this+0x50
    mbIsAnythingPaused          = false;                      // this+0x6C
    mfMugshotShowTimer          = -1.0f;                      // this+0x54
    meMugshotCaptureRaceCarIndex = ::E_ACTIVE_RACE_CAR_INDEX_INVALID; // this+0x48
    meMugshotShowRaceCarIndex    = ::E_ACTIVE_RACE_CAR_INDEX_INVALID; // this+0x4C
    meCaptureMugshotType        = GameStateModuleIO::E_IMAGE_TYPE_COUNT; // this+0x60 (6)
    meShowMugshotType           = GameStateModuleIO::E_IMAGE_TYPE_COUNT; // this+0x64 (6)

    // this+0x00..0x40: maCameraStatusData[8] = {INVALID(-1), 4} each.
    for (s32 liIndex = 0; liIndex < 8; ++liIndex)
    {
        maCameraStatusData[liIndex].meActiveRaceCarIndex = ::E_ACTIVE_RACE_CAR_INDEX_INVALID;
        maCameraStatusData[liIndex].meCameraStatus       = BrnNetwork::E_CAMERA_STATUS_COUNT;
    }
}

// ---------------------------------------------------------------------------
// Prepare and Release are no-ops; ARTIST82375420 inlines Destruct.
// ---------------------------------------------------------------------------
bool MugshotManager::Prepare()  { return true; }
bool MugshotManager::Release()  { return true; }
void MugshotManager::Destruct()
{
    ResetState();
    mRoadRuleMugshotBeatenRoadID = 0;
    mpGameStateModule = 0;
}

// ---------------------------------------------------------------------------
// ResetState. Shared body used by OnRoundStart /
// OnRoundEnd to reset both FSMs and the camera-status cache (round-boundary HIDWORD == 6).
// ---------------------------------------------------------------------------
void MugshotManager::ResetState()
{
    mfMugshotCaptureTimer       = -1.0f;
    meMugshotCaptureState       = E_MUGSHOT_CAPTURE_STATE_IDLE;
    mfMugshotShowTimer          = -1.0f;
    meMugshotShowState          = E_MUGSHOT_SHOW_STATE_IDLE;
    meCaptureMugshotType        = GameStateModuleIO::E_IMAGE_TYPE_COUNT;
    meShowMugshotType           = GameStateModuleIO::E_IMAGE_TYPE_COUNT;
    meMugshotCaptureRaceCarIndex = ::E_ACTIVE_RACE_CAR_INDEX_INVALID;
    meMugshotShowRaceCarIndex    = ::E_ACTIVE_RACE_CAR_INDEX_INVALID;
    mRoadRuleMugshotBeatenRoadID = (static_cast<u64>(6) << 32); // 0x600000000
    mbIsAnythingPaused          = false;

    for (s32 liIndex = 0; liIndex < 8; ++liIndex)
    {
        maCameraStatusData[liIndex].meActiveRaceCarIndex = ::E_ACTIVE_RACE_CAR_INDEX_INVALID;
        maCameraStatusData[liIndex].meCameraStatus       = BrnNetwork::E_CAMERA_STATUS_COUNT;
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
    s32 liPlayerIndex = 0;
    while (maCameraStatusData[liPlayerIndex].meActiveRaceCarIndex != lePlayerRaceCarIndex)
    {
        if (++liPlayerIndex >= 8)
            return false;
    }

    CGS_ASSERT_AT(maCameraStatusData[liPlayerIndex].meCameraStatus != BrnNetwork::E_CAMERA_STATUS_COUNT,
               "maCameraStatusData[liPlayerIndex].meCameraStatus != BrnNetwork::E_CAMERA_STATUS_COUNT", CGS_ARTIST_FILE, 435);

    if (maCameraStatusData[liPlayerIndex].meCameraStatus == BrnNetwork::E_CAMERA_STATUS_NONE)
        return false;
    return true;
}

// ---------------------------------------------------------------------------
// UpdateCameraStatusData. Copy each network player's active-race-car
// slot + camera status into maCameraStatusData[], padding the tail to {INVALID, COUNT}.
// ---------------------------------------------------------------------------
void MugshotManager::UpdateCameraStatusData(const GameStateModuleIO::PreWorldInputBuffer* lpInput)
{
    CGS_ASSERT_AT(lpInput != 0, "lpInput", CGS_ARTIST_FILE, 461);

    const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusInterface* lpPlayerStatusInterface =
        lpInput->GetPlayerStatusInterface();
    CGS_ASSERT_AT(lpPlayerStatusInterface != 0, "lpPlayerStatusInterface", CGS_ARTIST_FILE, 463);

    s32 liIndex = 0;
    const s32 liNumPlayers = lpPlayerStatusInterface->GetNumPlayers();
    for (; liIndex < liNumPlayers; ++liIndex)
    {
        // The console reads the player record directly; the bounds asserts below mirror its
        // GetPlayerStatusData asserts (file BrnNetworkModuleInGamePlayerStatusInterface.h).
        CGS_ASSERT_AT(liIndex >= 0, "liIndex >= 0", CGS_ARTIST_BRNNETWORKMODULEINGAMEPLAYERSTATUSINTERFACE_FILE, 256);
        CGS_ASSERT_AT(liIndex < liNumPlayers, "liIndex < miNumPlayers", CGS_ARTIST_BRNNETWORKMODULEINGAMEPLAYERSTATUSINTERFACE_FILE, 257);

        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpPlayerData =
            lpPlayerStatusInterface->GetPlayerStatusData(liIndex);
        maCameraStatusData[liIndex].meActiveRaceCarIndex =
            (::EActiveRaceCarIndex)lpPlayerData->meActiveRaceCarIndex;
        maCameraStatusData[liIndex].meCameraStatus       = lpPlayerData->meCameraStatus;
    }

    for (; liIndex < 8; ++liIndex)
    {
        maCameraStatusData[liIndex].meActiveRaceCarIndex = ::E_ACTIVE_RACE_CAR_INDEX_INVALID;
        maCameraStatusData[liIndex].meCameraStatus       = BrnNetwork::E_CAMERA_STATUS_COUNT;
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
    CGS_ASSERT_AT(mpGameStateModule != 0, "mpGameStateModule", CGS_ARTIST_FILE, 209);
    CGS_ASSERT_AT(mpGameStateModule->GetModeManager() != 0, "mpGameStateModule->GetModeManager()", CGS_ARTIST_FILE, 210);

    if (mbIsAnythingPaused)
        return;

    // Suppress mugshot capture during post-event states (unless it is the victory mugshot).
    const bool lbInPostEvent = mpGameStateModule->GetModeManager()->IsInPostEvent();
    if (lbInPostEvent && leMugshotTypeToCapture != GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT)
        return;

    // Resolve which active-race-car index plays the "show" target and which the "capture" target.
    ::EActiveRaceCarIndex leImageShowRaceCarIndex;
    ::EActiveRaceCarIndex leImageCaptureRaceCarIndex;
    if (lbMugshotRequiresBroadcast)
    {
        leImageShowRaceCarIndex    = leMugshotShowRaceCarIndex;
        leImageCaptureRaceCarIndex = leMugshotCaptureRaceCarIndex;
    }
    else
    {
        leImageShowRaceCarIndex    = leMugshotCaptureRaceCarIndex;
        leImageCaptureRaceCarIndex = leMugshotShowRaceCarIndex;
    }

    if (mpGameStateModule->GetPlayerActiveRaceCarIndex() == leMugshotCaptureRaceCarIndex)
    {
        // The local player is the SHOW target: drive the capture FSM if the new request out-ranks
        // any capture already pending.
        if (KAI_MUGSHOT_PRIORITIES[leMugshotTypeToCapture] < KAI_MUGSHOT_PRIORITIES[meCaptureMugshotType])
        {
            if (meMugshotCaptureState != E_MUGSHOT_CAPTURE_STATE_IDLE)
            {
                // Abort the capture already in flight before starting the new one.
                AbortMugshotGameAction lAbortMugshotAction;
                lAbortMugshotAction.meAbortedShowRaceCar = meMugshotShowRaceCarIndex;
                lAbortMugshotAction.mePlayerRaceCar      = mpGameStateModule->GetPlayerActiveRaceCarIndex();
                lAbortMugshotAction.meImageType          = meCaptureMugshotType;
                lAbortMugshotAction.mbZero               = false;

                CGS_ASSERT(lpOutput != 0, "lpOutput");
                CGS_ASSERT(lpOutput->GetGameActionQueue() != 0, "lpOutput->GetGameActionQueue()");
                lpOutput->GetGameActionQueue()->AddEvent(
                    reinterpret_cast<const CgsModule::Event*>(&lAbortMugshotAction),
                    KI_GAME_ACTION_ABORT_MUGSHOT, (s32)sizeof(AbortMugshotGameAction));
            }

            meMugshotShowRaceCarIndex = leImageCaptureRaceCarIndex;
            meCaptureMugshotType      = leMugshotTypeToCapture;
            meMugshotCaptureState     = E_MUGSHOT_CAPTURE_STATE_PREPARE_FOR_CAPTURE;
            mfMugshotCaptureTimer     = -1.0f;
        }
    }
    else if (mpGameStateModule->GetPlayerActiveRaceCarIndex() == leMugshotShowRaceCarIndex)
    {
        // The local player is the CAPTURE target: drive the show FSM (only when idle).
        if (meMugshotShowState == E_MUGSHOT_SHOW_STATE_IDLE
            && meMugshotCaptureState == E_MUGSHOT_CAPTURE_STATE_IDLE)
        {
            meMugshotCaptureRaceCarIndex = leImageShowRaceCarIndex;
            meShowMugshotType            = leMugshotTypeToCapture;
            meMugshotShowState           = E_MUGSHOT_SHOW_STATE_PREPARE_TO_CAPTURE_THEIR_MUGSHOT;
            mfMugshotShowTimer           = -1.0f;
        }
        else
        {
            return; // console LABEL_36: a capture/show already runs -- do not queue the broadcast.
        }
    }

    // Broadcast the "begin capture" GameAction.
    // Console order: the payload's +0x08 word receives the CAPTURE-resolved index and the
    // +0x0C word receives the SHOW-resolved index -- the opposite assignment
    // to the other builders' use of these slots. Write +0x08 = capture-resolved, +0x0C = show-resolved.
    StartMugshotGameAction lMugshotPrepareCaptureAction;
    lMugshotPrepareCaptureAction.mImageId        = mRoadRuleMugshotBeatenRoadID;
    lMugshotPrepareCaptureAction.meShowRaceCar   = leImageCaptureRaceCarIndex; // +0x08
    lMugshotPrepareCaptureAction.mePlayerRaceCar = leImageShowRaceCarIndex;    // +0x0C
    lMugshotPrepareCaptureAction.miStageTag      = 0;
    lMugshotPrepareCaptureAction.meImageType     = leMugshotTypeToCapture;
    lMugshotPrepareCaptureAction.mbFlagA         = false;
    lMugshotPrepareCaptureAction.mbBroadcast     = lbMugshotRequiresBroadcast;

    CGS_ASSERT(lpOutput != 0, "lpOutput");
    CGS_ASSERT(lpOutput->GetGameActionQueue() != 0, "lpOutput->GetGameActionQueue()");
    lpOutput->GetGameActionQueue()->AddEvent(
        reinterpret_cast<const CgsModule::Event*>(&lMugshotPrepareCaptureAction),
        KI_GAME_ACTION_START_MUGSHOT, (s32)sizeof(StartMugshotGameAction));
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
    const s32 liNumEvents = lpTakedownEventQueue->GetLength();
    for (s32 liEvent = 0; liEvent < liNumEvents; ++liEvent)
    {
        const TakedownEvent& lEvent = lpTakedownEventQueue->GetEvent(liEvent);
        const EActiveRaceCarIndex leTakedownAggressorRaceCarIndex = lEvent.meAggressorIndex;
        const EActiveRaceCarIndex leTakedownVictimRaceCarIndex    = lEvent.meVictimIndex;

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

        CGS_ASSERT_AT(mpGameStateModule != 0, "mpGameStateModule", CGS_ARTIST_FILE, 333);

        // Only react when the local player is the aggressor or the victim.
        const bool lbPlayerIsParty =
            mpGameStateModule->GetPlayerActiveRaceCarIndex() == (::EActiveRaceCarIndex)leTakedownAggressorRaceCarIndex
            || mpGameStateModule->GetPlayerActiveRaceCarIndex() == (::EActiveRaceCarIndex)leTakedownVictimRaceCarIndex;

        // The VICTIM's camera, not the player's: an aggressor's mugshot is taken BY the car that
        // was taken down. Console-faithful -- the gate walks maCameraStatusData for a record whose
        // active-race-car index equals the victim's and reports its camera status.
        const bool lbVictimHasCamera =
            lbPlayerIsParty && DoesPlayerHaveACamera((::EActiveRaceCarIndex)leTakedownVictimRaceCarIndex);

        // Which capture arm the two mode gates select. Re-derived from the export this wave: the
        // console decides the IMAGE TYPE here (online non-lobby -> MUGSHOT, free-burn lobby ->
        // FREEBURN_MUGSHOT) and passes the broadcast flag as a hard FALSE at both call sites. The
        // tree had those two arguments the other way round -- the manager's own meShowMugshotType
        // in the type seat and the 1/0 in the broadcast seat -- which both mis-typed the capture
        // and flipped StartMugshotCapture's show/capture resolution, since that routine swaps the
        // two race-car indices when the broadcast flag is set.
        const bool lbOnlineNonLobby = mpGameStateModule->IsOnlineGameMode()
                                   && !GameStateModuleIO::IsOnlineFreeBurnLobby(leGameModeType);
        const bool lbFreeBurnLobby  = GameStateModuleIO::IsOnlineFreeBurnLobby(leGameModeType);

        if (!lbPlayerIsParty)
        {
            continue;
        }
        if (!lbVictimHasCamera)
        {
            continue;
        }

        // Online (non-lobby) takedowns capture the full mugshot; free-burn-lobby takedowns capture
        // the free-burn one; everything else (the offline case) is skipped.
        if (lbOnlineNonLobby)
        {
            StartMugshotCapture(lpOutput, GameStateModuleIO::E_IMAGE_TYPE_MUGSHOT,
                                (::EActiveRaceCarIndex)leTakedownAggressorRaceCarIndex,
                                (::EActiveRaceCarIndex)leTakedownVictimRaceCarIndex, false);
        }
        else if (lbFreeBurnLobby)
        {
            StartMugshotCapture(lpOutput, GameStateModuleIO::E_IMAGE_TYPE_FREEBURN_MUGSHOT,
                                (::EActiveRaceCarIndex)leTakedownAggressorRaceCarIndex,
                                (::EActiveRaceCarIndex)leTakedownVictimRaceCarIndex, false);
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
    CGS_ASSERT_AT(lpInput != 0, "lpInput", CGS_ARTIST_FILE, 378);
    CGS_ASSERT_AT(lpInput->GetNetworkToGameStateInterface() != 0,
               "lpInput->GetNetworkToGameStateInterface()", CGS_ARTIST_FILE, 379);
    CGS_ASSERT_AT(lpInput->GetNetworkToGameStateInterface()->GetDirtyTrickQueue() != 0,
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
    bool lbReadyToCapture;
    if (meCaptureMugshotType == GameStateModuleIO::E_IMAGE_TYPE_PAYBACK_MUGSHOT)
        lbReadyToCapture = (mfMugshotCaptureTimer >= KF_WAIT_PAYBACK_MUGSHOT_DURATION);
    else
        lbReadyToCapture = (mfMugshotCaptureTimer >= KF_WAIT_MUGSHOT_DURATION);

    if (lbReadyToCapture)
    {
        mfMugshotCaptureTimer = -1.0f;
        meMugshotCaptureState = E_MUGSHOT_CAPTURE_STATE_CAPTURE_YOUR_MUGSHOT;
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

        CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 636);
        CGS_ASSERT_AT(lpOutput->GetGameActionQueue() != 0, "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 637);
        lpOutput->GetGameActionQueue()->AddGameAction(lMugshotAction);
    }
    // No DWARF local for the duration: the conditional is the test's own operand.
    else if (mfMugshotCaptureTimer >= ((meCaptureMugshotType == GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT)
                                           ? KF_CAPTURE_YOUR_VICTORY_MUGSHOT_DURATION
                                           : KF_CAPTURE_YOUR_MUGSHOT_DURATION))
    {
        mfMugshotCaptureTimer = -1.0f;
        meMugshotCaptureState = E_MUGSHOT_CAPTURE_STATE_TAKE_MUGSHOT;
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

        CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 687);
        CGS_ASSERT_AT(lpOutput->GetGameActionQueue() != 0, "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 688);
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

            CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 713);
            CGS_ASSERT_AT(lpOutput->GetGameActionQueue() != 0, "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 714);
            lpOutput->GetGameActionQueue()->AddGameAction(lMugshotAction);

            meMugshotCaptureState        = E_MUGSHOT_CAPTURE_STATE_IDLE;
            mRoadRuleMugshotBeatenRoadID = 0;   // ARTIST std of 0 to +0x40 (0x82383750)
            mfMugshotCaptureTimer        = -1.0f;
            meCaptureMugshotType         = GameStateModuleIO::E_IMAGE_TYPE_COUNT;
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

        CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 775);
        CGS_ASSERT_AT(lpOutput->GetGameActionQueue() != 0, "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 776);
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

        CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 812);
        CGS_ASSERT_AT(lpOutput->GetGameActionQueue() != 0, "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 813);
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

        CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 831);
        CGS_ASSERT_AT(lpOutput->GetGameActionQueue() != 0, "lpOutput->GetGameActionQueue()", CGS_ARTIST_FILE, 832);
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
    mbIsAnythingPaused = lbIsAnythingPaused;

    UpdateCameraStatusData(lpInput);
    ProcessTakedownEvents(lpInput, lpOutput, lpTakedownEventQueue, leGameModeType);
    CheckForSuccessfulPayback(lpInput, lpOutput);

    // Advance both timers by the frame's delta-time (the game timer status's base step *
    // multiplier, the words at +0x04/+0x08); -1.0f means "freshly armed", which seeds the timer at
    // 0.0f without advancing.
    const GameStateModuleIO::TimerStatusInterface* lpTimer = lpInput->GetTimerStatusInterface();
    const f32 lfDeltaTime = lpTimer->GetGameTimerStatus()->GetCurrentTimeStep();

    if (mfMugshotShowTimer == -1.0f)
        mfMugshotShowTimer = 0.0f;
    else
        mfMugshotShowTimer = lfDeltaTime + mfMugshotShowTimer;

    if (mfMugshotCaptureTimer == -1.0f)
        mfMugshotCaptureTimer = 0.0f;
    else
        mfMugshotCaptureTimer = lfDeltaTime + mfMugshotCaptureTimer;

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
            CGS_FAIL("Unknown mugshot capture state: ");
            break;
    }

    // ---- show FSM ----
    switch (meMugshotShowState)
    {
        case E_MUGSHOT_SHOW_STATE_IDLE:
            break;
        case E_MUGSHOT_SHOW_STATE_PREPARE_TO_CAPTURE_THEIR_MUGSHOT:
            if (mfMugshotShowTimer >= KF_WAIT_MUGSHOT_DURATION)
            {
                mfMugshotShowTimer = -1.0f;
                meMugshotShowState = E_MUGSHOT_SHOW_STATE_CAPTURE_THEIR_MUGSHOT;
            }
            break;
        case E_MUGSHOT_SHOW_STATE_CAPTURE_THEIR_MUGSHOT:
            HandleCapturingTheirMugshot(lpOutput);
            break;
        case E_MUGSHOT_SHOW_STATE_SHOW_THEIR_MUGSHOT:
            HandleShowingTheirMugshot(lpOutput);
            break;
        default:
            CGS_FAIL("Unknown mugshot victim state: ");
            break;
    }
}

// ---------------------------------------------------------------------------
// ProcessImageReceivedEvent. A remote player's mugshot arrived: if we are not
// already showing one (and not in a blocked post-event-camera state), latch it and arm the show FSM.
// ---------------------------------------------------------------------------
void MugshotManager::ProcessImageReceivedEvent(const OnlineImageReceivedEvent* lpImageReceivedEvent)
{
    CGS_ASSERT_AT(lpImageReceivedEvent != 0, "lpImageReceivedEvent", CGS_ARTIST_FILE, 853);
    CGS_ASSERT_AT(mpGameStateModule != 0, "mpGameStateModule", CGS_ARTIST_FILE, 854);
    CGS_ASSERT_AT(mpGameStateModule->GetModeManager() != 0, "mpGameStateModule->GetModeManager()", CGS_ARTIST_FILE, 855);

    // console gate: proceed when the show FSM is idle, OR it is in the capture-their state AND the
    // current mode is NOT in a blocked post-event camera state.
    bool lbAcceptImage;
    if (meMugshotShowState == E_MUGSHOT_SHOW_STATE_IDLE)
    {
        lbAcceptImage = true;
    }
    else if (meMugshotShowState == E_MUGSHOT_SHOW_STATE_CAPTURE_THEIR_MUGSHOT)
    {
        lbAcceptImage = !mpGameStateModule->GetModeManager()->IsInPostEvent();
    }
    else
    {
        lbAcceptImage = false;
    }

    if (lbAcceptImage)
    {
        const GameStateModuleIO::EImageType leImageType = lpImageReceivedEvent->meImageType;
        if (leImageType <= GameStateModuleIO::E_IMAGE_TYPE_ROAD_RULE_CRASH_MUGSHOT) // <= 4
        {
            meShowMugshotType            = leImageType;
            meMugshotCaptureRaceCarIndex = (::EActiveRaceCarIndex)lpImageReceivedEvent->miCaptureCarWord;
            mfMugshotShowTimer           = -1.0f;
            meMugshotShowState           = E_MUGSHOT_SHOW_STATE_SHOW_THEIR_MUGSHOT;
            mRoadRuleMugshotBeatenRoadID = lpImageReceivedEvent->mImageId;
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
    const CgsID lCachedRoadID = lBeatenRoadID;

    if (DoesPlayerHaveACamera(mpGameStateModule->GetPlayerActiveRaceCarIndex()))
    {
        mRoadRuleMugshotBeatenRoadID = lCachedRoadID;
        // leScoreType == 0 -> +3 (E_IMAGE_TYPE_ROAD_RULE_TIME_MUGSHOT);
        // leScoreType != 0 -> +4 (E_IMAGE_TYPE_ROAD_RULE_CRASH_MUGSHOT).
        const GameStateModuleIO::EImageType leImageType =
            (GameStateModuleIO::EImageType)((leScoreType != 0 ? 1 : 0) + 3);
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
    StartMugshotCapture(lpOutput, GameStateModuleIO::E_IMAGE_TYPE_VICTORY_MUGSHOT,
                        mpGameStateModule->GetPlayerActiveRaceCarIndex(),
                        mpGameStateModule->GetPlayerActiveRaceCarIndex(), false);
}

// ---------------------------------------------------------------------------
// ProcessAbortCaptureEvent. The image layer aborted an in-flight capture:
// reset whichever FSM (capture if mbAbortCaptureMachine, else show) back to IDLE.
// ---------------------------------------------------------------------------
void MugshotManager::ProcessAbortCaptureEvent(const OnlineImageCaptureAbortedEvent* lpAbortEvent)
{
    CGS_ASSERT_AT(lpAbortEvent != 0, "lpAbortEvent", CGS_ARTIST_FILE, 889);

    if (lpAbortEvent->mbAbortCaptureMachine)
    {
        mfMugshotCaptureTimer        = -1.0f;
        meMugshotCaptureState        = E_MUGSHOT_CAPTURE_STATE_IDLE;
        mRoadRuleMugshotBeatenRoadID = (static_cast<u64>(6) << 32); // HIDWORD reset to COUNT(6)
        meCaptureMugshotType         = GameStateModuleIO::E_IMAGE_TYPE_COUNT;
    }
    else
    {
        mfMugshotShowTimer = -1.0f;
        meMugshotShowState = E_MUGSHOT_SHOW_STATE_IDLE;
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
    meMugshotCaptureState = leNewCaptureState;
}

void MugshotManager::ChangeState(EMugshotShowState leNewShowState)
{
    meMugshotShowState = leNewShowState;
}

void MugshotManager::UpdateFSMTimers(const GameStateModuleIO::TimerStatusInterface* lpTimerStatusInterface)
{
    const f32 lfDeltaTime = lpTimerStatusInterface->GetGameTimerStatus()->GetCurrentTimeStep();
    if (mfMugshotShowTimer == -1.0f)
        mfMugshotShowTimer = 0.0f;
    else
        mfMugshotShowTimer += lfDeltaTime;
    if (mfMugshotCaptureTimer == -1.0f)
        mfMugshotCaptureTimer = 0.0f;
    else
        mfMugshotCaptureTimer += lfDeltaTime;
}

} // namespace BrnGameState

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNNETWORKMODULEINGAMEPLAYERSTATUSINTERFACE_FILE
