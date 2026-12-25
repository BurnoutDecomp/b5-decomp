#include "GameSource/GameState/BrnGameStateModuleIO.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\BrnGameStateModuleIO.h"
#include <cstring>                                   // std::memset (OutputBuffer::Construct's console zero-fills)
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CgsDev::Assert Begin/Fire/EndAssert
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueue.h" // RequestInterface<3072> (the +0x3414 member's real type)
#include "GameSource/GameState/BrnGameStateSharedIO.h"            // RaceCarRaceDistanceInterface / ScoringOutputInterface / OnlineScoringOutputInterface (the tail members' real types)
#include "GameSource/World/EntityModules/TriggerEntityModule/SharedIO/BrnTriggerEntityModuleInputInterface.h" // TriggerManagementInputInterface (Construct's two embedded queues)
#include "GameSource/Network/SharedIO/BrnNetworkModuleGameStateIOInterfaces.h"    // GameStateToNetworkInterface (the +0x4190 seat's real type; sizeof for its seat static_assert)
#define CGS_ARTIST_BRNGAMESTATEMODULEIO_FILE "..\\..\\..\\GameSource\\GameState/BrnGameStateModuleIO.h"
// =============================================================================
// BrnGameState::GameStateModuleIO buffer accessors.
//
// Two TUs land here: the GameStateModuleIO TU (15 lock-guarded buffer accessors across
// PreWorldInputBuffer/PostWorldInputBuffer/OutputBuffer) and the OutputBuffer TU (18 OutputBuffer
// accessors). Every body asserts the buffer's lock state (read-lock bit 4 for const getters,
// write-lock bit 3 for non-const getters/setters) then returns/reads the member at its exact X360
// offset. The X360-baked file/line strings are emitted via the explicit Begin/Fire/End sequence
// (NOT CGS_ASSERT, which would stamp __FILE__/__LINE__).
// =============================================================================

namespace BrnGameState
{
namespace GameStateModuleIO
{

// =====================  PreWorldInputBuffer  =====================

// The console's CreateIOBuffer<PreWorldInputBuffer> runs this on every buffer it stages. In
// console order:
//     *this = 1                                                  // IOBuffer status: constructed
//     TimerStatusInterface::Clear(this + 4)
//     the 21 ControllerInput bytes (+0x34..+0x48) = 0
//     VariableEventQueue<1536,16>::Construct(this + 0x4C)       // mGameEventQueue
//     TakedownEvent<..,8>::Construct(this + 0x660)              // mTakedownEventInputQueue
//     the network-to-game-state interface at +0x7B0: its five queue Constructs and a zero
//         frame counter (NetworkToGameStateInterface::Construct, inlined)
//     BindResult<..,8>::Construct(this + 0x2BE8), UnBindResult<..,8>::Construct(this + 0x2C54),
//         this + 0x2CC0 = -1                                     // ControllerToGameStateInterface
//     InGamePlayerStatusData::Clear x 8 from this + 0x2CC8, then miNumPlayers = 0 and the
//         game name emptied                                      // InGamePlayerStatusInterface::Clear
//     PlayerResultsInterface::Clear(this + 0x36B8)
//     this + 0x3798 = 0                                          // mbInvitesOpen
void PreWorldInputBuffer::Construct()
{
    CgsModule::IOBuffer::Construct();

    mTimerStatusInterface.Clear();

    mControllerInput.mbAcceptPressed               = false;
    mControllerInput.mbStartPressed                = false;
    mControllerInput.mbSelectBackPressed           = false;
    mControllerInput.mbCancelPressed               = false;
    mControllerInput.mbUpPressed                   = false;
    mControllerInput.mbDownPressed                 = false;
    mControllerInput.mbLeftPressed                 = false;
    mControllerInput.mbRightPressed                = false;
    mControllerInput.mbLeftShoulderPressed         = false;
    mControllerInput.mbLeftShoulderDown            = false;
    mControllerInput.mbRightShoulderPressed        = false;
    mControllerInput.mbRightShoulderDown           = false;
    mControllerInput.mbDirtyTrickPressed           = false;
    mControllerInput.mbImpactTimeDown              = false;
    mControllerInput.mbCrashModePressed            = false;
    mControllerInput.mbCrashbreakerPressed         = false;
    mControllerInput.mbStartEventPressed           = false;
    mControllerInput.mbRaceModePressed             = false;
    mControllerInput.mbAcceleratePressed           = false;
    mControllerInput.mbMaxPlayerStatsCheatActivate = false;
    mControllerInput.mbDPadLeftPressed             = false;

    mGameEventQueue.Construct();
    mTakedownEventInputQueue.Construct();
    mNetworkToGameStateInterface.Construct();
    mControllerToGameStateInterface.Construct();

    mPlayerStatusInterface.Clear();
    mNetworkPlayerResultsInterface.Clear();
    mbInvitesOpen = false;
}

// DestroyIOBuffer<PreWorldInputBuffer> runs this before it frees the buffer. In console order:
// the game-event queue's Destruct, the takedown input queue's inlined Destruct (its length store
// at +0x668), and the base's Destruct.
void PreWorldInputBuffer::Destruct()
{
    mGameEventQueue.Destruct();
    mTakedownEventInputQueue.Destruct();

    CgsModule::IOBuffer::Destruct();
}















// =====================  PostWorldInputBuffer  =====================

// The console's CreateIOBuffer<PostWorldInputBuffer> runs this on every buffer it stages. In
// console order:
//     *this = 1                                                  // IOBuffer status: constructed
//     RaceCarCrashEvent<..,8>::Construct(this + 0x10)            // mRaceCarCrashEventQueue
//     ContactSpyInterface::Construct(this + 0x6E30)              // mContactSpyInterface
//     the vehicle output interface at +0x220, inlined: its traffic-state and impact queues and its
//         game-event queue constructed, the used-cars bits and the five aggressive-driving
//         flags zeroed                                           // VehicleOutputInterface::Construct
//     VariableEventQueue<1024,16>::Construct, then ::Clear (this + 0x6E34)
//                                                                // mTriggerEntityOutputInterface
//     RCEntityActiveRaceCarOutputInterface::Clear(this + 0x7250) // mActiveRaceCarOutputInterface
//     the vehicle output interface cleared, inlined: both queue lengths zeroed, the game-event
//         queue cleared, the used-cars bits and the flags zeroed again
//                                                                // VehicleOutputInterface::Clear
//     VariableEventQueue<1536,16>::Construct(this + 0xA4B0)      // mGameEventQueue
//     35 x { +0x140C[i] = FLT_MAX; +0x1498[i] = 0x7FFF } over +0xAAC0, inlined
//                                                                // AICarOutputInterface::Construct
//     TrafficTypeResponse<..,32>::Construct(this + 0xBFA8)      // mTrafficTypeResponseQueue
// The global race-car output interface (+0x9B40) and mbIsInPictureParadise (+0xC1B8) are not
// touched: the post-world update step writes both every frame before anything reads them.
void PostWorldInputBuffer::Construct()
{
    CgsModule::IOBuffer::Construct();

    mRaceCarCrashEventQueue.Construct();
    mContactSpyInterface.Construct();
    mVehicleOutputInterface.Construct();
    mTriggerEntityOutputInterface.Construct();
    mTriggerEntityOutputInterface.Clear();
    mActiveRaceCarOutputInterface.Clear();
    mVehicleOutputInterface.Clear();
    mGameEventQueue.Construct();
    mAICarOutputInterface.Construct();
    mTrafficTypeResponseQueue.Construct();
}

// DestroyIOBuffer<PostWorldInputBuffer> runs this before it frees the buffer. In console order:
// the game-event queue's Destruct, the contact-spy handle re-initialised with its own Construct
// (the console calls Construct here, not a destructor), the crash-event and traffic-type
// response queues' inlined Destruct (one length store each), and the base's Destruct.
void PostWorldInputBuffer::Destruct()
{
    mGameEventQueue.Destruct();
    mContactSpyInterface.Construct();
    mRaceCarCrashEventQueue.Destruct();
    mTrafficTypeResponseQueue.Destruct();

    CgsModule::IOBuffer::Destruct();
}



















// =====================  OutputBuffer (GameStateModuleIO TU)  =====================

// ----------------------------------------------------------------------------
// X360 0x82382940 - OutputBuffer::Construct.
//
// The console body is fully recovered; its construct list (verbatim, by byte offset) is:
//     *this            = 1                                       // IOBuffer status: constructed
//     VariableEventQueue<13312,16>::Construct(this + 4)          // mGameActionQueue    @ +0x0004
//     VariableEventQueue<3072,16>::Construct (this + 13332)      // ResourceRequestIface@ +0x3414
//     VariableEventQueue<3072,16>::Clear     (this + 13332)
//     this+16420 = 0; this+16424 = 1.0f                          // TimerRequestInterface
//     this+16428 = 0; this+16432 = 1.0f                          // second TimerRequests
//     this+16440 = false; this+16436 = 0                         // FrameRateTypeRequestInterface
//     TakedownEvent<..,8>::Construct         (this + 16448)      // TakedownEventOutputQ@ +0x4040
//     DirtyTrickEvent<..,28>::Construct      (this + 16784)
//     GameStateToNetworkInterface::Clear     (this + 16784)
//     BaseInputEvent<..,8>::Construct        (this + 17324)      // input BIND request queue
//     BaseInputEvent<..,8>::Construct        (this + 17400)      // input UNBIND request queue
//     this+17332 = 0; this+17408 = 0
//     GameStateToGuiInterface::Construct     (this + 17488)      // @ +0x4450
//     VariableEventQueue<18432,16>::Construct(this + 18496)      // GuiEventQueue       @ +0x4840
//     VariableEventQueue<131072,16>::Construct(this + 36944)     // TriggerMgmtIface    @ +0x9050
//     InRemoveTriggerEvent<..,256>::Construct(this + 168032)
//     VariableEventQueue<4096,16>::Construct (this + 169068)
//     this+173180 = 3 (EPaybackType); this+173184 = -1 (aggressor)
//     Time::SetFloatVal(this + 173188, 0.0f)
//     8 x s32 zeroed from this+173196; this+173228 = 0.0f; this+173232 = 0
//     memset(this + 173240, 0, 2736)                             // ScoringOutputInterface
//     this+175860 = -1; 8 x s32 = -1 from this+176008
//     this+176336 = 0; this+176344/348/352/356 = -1
//     this+184768 = 0; this+192484 = 0; this+192488/489/490 = 0
//
// ⚠️ FLAG (PC, partial): this model still carries several of those members as OPAQUE u8 storage
// (see the private section below), so only the members that are real typed objects here can be
// constructed. Grow this body as each opaque span is typed; do NOT pretend the buffer is fully
// constructed -- the explicit "STILL NOT MADE" list at the end of the body is the checklist.
// ----------------------------------------------------------------------------
void OutputBuffer::Construct()
{
    // The re-homed +0x3414 member must occupy EXACTLY the console's span, or every later
    // offset in this buffer moves. RequestInterface<3072> is pointer-free, so its host size
    // is the console's.
    CGS_STATIC_ASSERT((sizeof(BrnResource::GameDataIO::RequestInterface<3072>)
                      == (0x4024 - 0x3414)),
                  "ResourceRequestInterface must be exactly 3088 bytes (RequestInterface<3072>)");

    CgsModule::IOBuffer::Construct();

    // Constructed WITHOUT the write lock on purpose: the console does the same (Construct runs
    // before anybody can lock the buffer), and the queue's own Construct is what makes
    // AddEvent/Append legal at all.
    reinterpret_cast<GameActionQueue*>(&mGameActionQueueStorage)->Construct();

    // ⭐ 2026-08-01: the console's own construct list (transcribed above) runs
    //     VariableEventQueue<3072,16>::Construct(this + 13332)
    //     VariableEventQueue<3072,16>::Clear    (this + 13332)
    // on the resource-request interface. It was missing here, so EVERY producer that reaches
    // GetResourceRequestInterface() -- TriggerQueryManager::Prepare, GameStateModule::Prepare's
    // list stages, StreetManager::LoadAIData, StuntManager::LoadDistrictMap -- would have been
    // AddEvent-ing onto an unconstructed queue. Now real.
    {
        BrnResource::GameDataIO::RequestInterface<3072>* lpRequests =
            reinterpret_cast<BrnResource::GameDataIO::RequestInterface<3072>*>(
                &mResourceRequestInterfaceStorage);
        lpRequests->mRequestQueue.Construct();
        lpRequests->mRequestQueue.Clear();
    }

    // ARTIST8238298C..A0 resets both timers, then the frame-rate request.
    mTimerRequestInterface.Clear();
    mFrameRateTypeRequestInterface.Clear();

    // ⭐ 2026-09-03 (takedown wave, run 9): the console's
    //     TakedownEvent<..,8>::Construct(this + 16448)          // TakedownEventOutputQ @ +0x4040
    // was on the "STILL NOT MADE" list below; TakedownManager::ProcessTakedownEvent @0x82393D40
    // AddEvents onto it, and the first real takedown fired "mpEvents != NULL" and wrote through
    // null. The real queue is now an embedded typed member, constructed by name.
    mTakedownEventOutputQueue.Construct();

    //     DirtyTrickEvent<..,28>::Construct(this + 16784)
    //     GameStateToNetworkInterface::Clear(this + 16784)
    // == GameStateToNetworkInterface::Construct (the queue's Construct, then Clear: mapping rows
    // -1, free-burn flags false, game mode -1, online / car-select false). PaybackManager::Update
    // appends onto this queue every frame and ChallengeManager::WriteDataToOutput writes the
    // free-burn flags, so the queue has to point at its own storage before either runs.
    mGameStateToNetworkInterface.Construct();

    //     BaseInputEvent<..,8>::Construct(this + 17324); BaseInputEvent<..,8>::Construct(this + 17400)
    //     this+17332 = 0; this+17408 = 0
    // == GameStateToControllerInterface::Construct (both request queues, then Clear).
    mGameStateToControllerInterface.Construct();

    // ⭐⭐ 2026-08-01 (BridgeGameStateToWorld wave): the console's construct list for the members
    // that bridge READS. Until now every one of these was inside an opaque blob, so none of them
    // could be built -- and BridgeGameStateToWorld hands five of them straight to the world's
    // Append*/Set* legs. Reading an unconstructed VariableEventQueue fires its own
    // "Not Constructed" assert (CgsVariableEventQueue.h) and hands the destination a garbage
    // length; that is exactly the hazard the trigger wave found on the resource-request queue,
    // one layer along. These are the console's OWN calls, transcribed above and now made:
    //     VariableEventQueue<131072,16>::Construct(this + 36944)   // mgmt add queue
    //     InRemoveTriggerEvent<..,256>::Construct (this + 168032)  // mgmt remove queue
    //     VariableEventQueue<4096,16>::Construct  (this + 169068)  // trigger-query interface

    // ⭐⭐ 2026-08-27 (stunt-races frontier round 2, defect D2): the console's
    //     GameStateToGuiInterface::Construct(this + 17488)
    // -- transcribed in the list above and, until today, sitting in the "STILL NOT MADE"
    // checklist at the end of this body because the member was an opaque span. It is now a typed
    // member (see its ⚠️ in the header) and its Construct (X360 0x82379908) is bodied in
    // BrnGameStateToGuiIOInterfaces.cpp, so the console's own call is finally made.
    //
    // WITHOUT it every EventQueue inside the interface stayed mpEvents == NULL / miMaxLength == 0
    // -- the buffer is value-initialised by `new OutputBuffer()`, and BaseEventQueue's Construct
    // is the only thing that points a queue at its inline storage. The first publisher to fire
    // was ModeManager::FinishCurrentMode -> AddFinishedRaceEvent at the end of the first stunt
    // run; run scratch/flow_run/20260827_134528/BrnGame.log ends
    //     [ASSERT 30517] mpEvents != NULL (CgsBaseEventQueue.h:35)
    //     [ASSERT 30518] EventQueue::AddEvent - Reached Max length (CgsBaseEventQueue.h:36)
    //     [EXCEPTION] EXCEPTION_ACCESS_VIOLATION ... WRITING 0x0000000000000000
    // -- assert-is-not-a-guard: AddEvent appends unconditionally (console behaviour), so both
    // tripwires fired and the store went through anyway. The four other Add* publishers on this
    // interface (BrnPaybackManager's dirty-trick pair, overtake, took-lead/last/on-tail) were
    // sitting on the same null and would each have crashed in turn.
    //
    // Constructed WITHOUT the write lock for the same reason the two queues above are: Construct
    // runs before anybody can lock the buffer.
    mGameStateToGuiInterface.Construct();
    // ARTIST 823829E0..E4 constructs the real 18432-byte GUI event queue,
    // followed by the trigger interfaces at 823829E8..2A18.
    mGuiEventQueue.Construct();
    mTriggerManagementInputInterface.Construct();
    mTriggerQueryInputInterface.Construct();

    //     this+173180 = 3 (EPaybackType); this+173184 = -1 (aggressor)
    //     Time::SetFloatVal(this + 173188, 0.0f)
    // NOTE the payback seeds are NOT zero: the console's "no payback" idle value is 3, and the
    // aggressor is the invalid active-race-car index. BridgeGameStateToWorld copies both into the
    // world input buffer every frame, so a zero-initialised buffer would publish payback type 0
    // (a REAL payback kind) with aggressor car 0 from the first frame the bridge runs.
    meActivePaybackType      = static_cast<BrnNetwork::EPaybackType>(3);
    meActivePaybackAggressor = ::E_ACTIVE_RACE_CAR_INDEX_INVALID;   // the GLOBAL enum -- see the accessor's ⚠️
    mGameModeElapsedTime.SetFloatVal(0.0f);   // Time::SetFloatVal(this + 173188, 0.0f)

    //     8 x s32 zeroed from this+173196; this+173228 = 0.0f; this+173232 = 0
    // == RaceCarRaceDistanceInterface::Clear (X360 0x82357470) on the +173196 member.
    reinterpret_cast<RaceCarRaceDistanceInterface*>(&mRaceCarRaceDistanceInterfaceStorage)->Clear();

    //     memset(this + 173240, 0, 2736)   // the scoring snapshot, console width
    std::memset(&mScoringOutputInterfaceStorage, 0, sizeof(mScoringOutputInterfaceStorage));
    // ARTIST 82382AA0 stores -1 at scoring +0xA3C after the zero fill.
    CGS_STATIC_ASSERT((sizeof(ScoringOutputInterface) == sizeof(mScoringOutputInterfaceStorage)),
                  "complete ARTIST scoring snapshot fits its existing storage exactly");
    reinterpret_cast<ScoringOutputInterface*>(&mScoringOutputInterfaceStorage)->meGameModeType = E_MODE_NONE;

    // ARTIST 0x82382A98..0x82382AB0: Clear, the eight -1 award words; nothing else of the interface is written.
    reinterpret_cast<OnlineScoringOutputInterface*>(&mOnlineScoringOutputInterfaceStorage)->Clear();
    mInterestInterface.Construct();                  // 0x82382AD0
    GetGameModeOutputInterface()->Construct();       // 0x82382AF0..0x82382AFC
    // The three flags and the two tables alternate: the address formation order at 0x82382ADC..0x82382AEC.
    mbControllerActive                      = false; // 0x82382B00
    mSetUpAllEventStartsInterface.Construct();       // 0x82382B04
    mbSetUpAllEventStartsInterfaceIsValid   = false; // 0x82382B08
    mSpecificGameModeEventInterface.Construct();     // 0x82382B0C
    mbSpecificGameModeEventInterfaceIsValid = false; // 0x82382B10

    // ⚠️ STILL NOT MADE, and named so nobody has to re-derive them:
    //   * TakedownEvent<..,8>::Construct(this + 16448) -- ⭐ MADE 2026-09-03 (takedown wave), see the
    //     ConstructTakedownEventOutputQueue call above; no longer on this list.
    //   * DirtyTrickEvent<..,28>::Construct + GameStateToNetworkInterface::Clear (this + 16784)
    //     -- MADE, see the mGameStateToNetworkInterface.Construct() call above.
    //   * the two input bind/unbind request queues (this + 17324 / 17400) -- MADE, see the
    //     mGameStateToControllerInterface.Construct() call above.
    //   * GameStateToGuiInterface::Construct (this + 17488) -- ⭐ MADE 2026-08-27 (defect D2),
    //     see the call above; it is no longer on this list.
}

// DestroyIOBuffer<OutputBuffer> runs this before it frees the buffer. In console order:
//     VariableEventQueue<13312,16>::Destruct(this + 4)           // the game-action queue
//     this+16456 = 0                                             // takedown output queue length
//     8 x s32 = -1 from this+176008                              // maOnlineAwards
//     IOBuffer::Destruct(this)
// The takedown queue's Destruct is the inlined one-store BaseEventQueue::Destruct, and the -1
// block is the same online-award reset Construct stamps.
void OutputBuffer::Destruct()
{
    reinterpret_cast<GameActionQueue*>(&mGameActionQueueStorage)->Destruct();
    mTakedownEventOutputQueue.Destruct();

    // DWARF's call list names OnlineScoringOutputInterface::Clear (header-inline, BrnGameStateSharedIO.h).
    reinterpret_cast<OnlineScoringOutputInterface*>(&mOnlineScoringOutputInterfaceStorage)->Clear();

    CgsModule::IOBuffer::Destruct();
}






// X360 0x8231D4B8 - the SAME console accessor as GetGameActionQueue() above, reached under its
// concrete return type. [challenge-manager mount 2026-09-07]
//
// There is no second symbol in the image: ChallengeManager::PreWorldUpdate @0x82353640 calls
// `BrnGameState__GameStateModuleIO__Ou` five times (0x8235369C / 0x823536FC / 0x82353714 /
// 0x82353754 / 0x8235377C) and null-checks the first result against the assert string
// "lpOutput->GetGameActionQueue()" (BrnChallengeManager.cpp:0x2B1) -- that truncated symbol is
// 0x8231D4B8, the write-lock game-action-queue accessor, and the member it returns is this+0x04.
// The host split exists only because GameStateModuleIO::GameActionQueue is a forward-declared
// incomplete type at the ChallengeManager call sites, which therefore cannot AddEvent through it;
// this twin hands back the same member as the complete VariableEventQueue<13312,16>. Same member,
// same write lock, same X360 address -- so the two must never diverge.
CgsModule::VariableEventQueue<13312, 16>* OutputBuffer::GetGuiOutputQueue()
{
    CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing\n");
    return reinterpret_cast<CgsModule::VariableEventQueue<13312, 16>*>(&mGameActionQueueStorage);
}



// X360 0x8231D8A8 - write-lock accessor for the game-state-to-GUI interface (this+0x4450).
GameStateToGuiInterface* OutputBuffer::GetGameStateToGuiInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_FILE, 296);
    return &mGameStateToGuiInterface;
}

// X360 0x823B9D80 - read-lock (const) twin accessor for the game-state-to-GUI interface (this+0x4450,
// == 17488). class:BrnGameState catch-all TU; BridgeGameStateToGui reads it under a read lock.
const GameStateToGuiInterface* OutputBuffer::GetGameStateToGuiInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 295);
    return &mGameStateToGuiInterface;
}






// ---- BridgeGameStateToWorld (X360 0x823E1890) read side -------------------------------------
// The four sources that bridge reads off this buffer, in the order it reads them.




// ARTIST's unbound player index -1 selects the 296 bytes immediately before
// scoring storage. Address them as part of the complete OutputBuffer object.
const u8* OutputBuffer::GetUnboundPlayerScoreBytes() const
{
    CGS_STATIC_ASSERT((offsetof(OutputBuffer, mScoringOutputInterfaceStorage) >= sizeof(CarScoreData)),
                      "unbound score span must remain within OutputBuffer");
    CGS_STATIC_ASSERT((offsetof(OutputBuffer, mScoringOutputInterfaceStorage) <= sizeof(OutputBuffer)),
                      "scoring storage must be within OutputBuffer");
#if defined(D_PLATFORM_X360) && D_PLATFORM_X360
    CGS_STATIC_ASSERT((offsetof(OutputBuffer, mScoringOutputInterfaceStorage) == 0x2a4b8),
                      "ARTIST scoring output offset");
    CGS_STATIC_ASSERT((sizeof(CarScoreData) == 0x128), "ARTIST score record size");
    CGS_STATIC_ASSERT((offsetof(OutputBuffer, mScoringOutputInterfaceStorage) - sizeof(CarScoreData) == 0x2a390),
                      "ARTIST unbound score span");
#endif
    return reinterpret_cast<const u8*>(this) + offsetof(OutputBuffer, mScoringOutputInterfaceStorage) - sizeof(CarScoreData);
}

// =====================  OutputBuffer (OutputBuffer TU)  =====================



















} // namespace GameStateModuleIO
} // namespace BrnGameState

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNGAMESTATEMODULEIO_FILE
