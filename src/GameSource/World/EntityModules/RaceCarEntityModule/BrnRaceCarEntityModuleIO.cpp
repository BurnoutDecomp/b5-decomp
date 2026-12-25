// ============================================================================
// b5-decomp/src/GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModuleIO.cpp
//
// Out-of-line bodies for the BrnWorld::RaceCarEntityModuleIO IO-buffer accessors that the
// X360 build emitted out-of-line (the const/non-const overloads that did not get inlined).
// Every body asserts the buffer's lock bit then returns &member:
//   write-lock (eStatusLockedForWrite, status>>3 &1) => IsBufferLockedForWriting(), non-const
//   read-lock  (eStatusLockedForRead,  status>>4 &1) => IsBufferLockedForReading(),  const
// Offsets follow the member layout. Matching builds use the recorded assertion locations.
// Normal builds use the current source location.
//
// CORRECTION (1): X360 0x8279E310 is the non-const InputBuffer_PostPhysics::GetSceneInputInterface()
//   (write-lock, returns &mSceneInputInterface at this+29856), NOT a non-const GetContactSpyInterface.
// CORRECTION (2): there is no non-const GetContactSpyInterface in the DWARF, so none is emitted.
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // CGS_ASSERT
#include <cstring>                                    // std::memcpy (SetTrafficToRaceCarInterface_PreScene)
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\racecarentitymodule\\BrnRaceCarEntityModuleIO.h"
namespace BrnWorld
{
namespace RaceCarEntityModuleIO
{

// ---- OutputBuffer_Prepare ---------------------------------------------------

// X360 0x822EA380 -- IOBuffer status, then the resource-request ring's Construct + Clear.
void OutputBuffer_Prepare::Construct()
{
    CgsModule::IOBuffer::Construct();
    mResourceRequestInterface.mRequestQueue.Construct();
    mResourceRequestInterface.mRequestQueue.Clear();
}

// ---- InputBuffer_PreScene ---------------------------------------------------

// X360 0x8279D060 (W, :164) -- mutable game-action queue accessor.
// X360 0x822EA3C0 -- DWARF BrnRaceCarEntityModuleIO.cpp:56 (local leActiveRaceCarIndex :58).
// Console order: the IOBuffer status, TimerStatusInterface::Clear(+0x5C), Camera::Construct
// (+0x90), mPlayerVehicleControls zeroed as a block (seven `std 0` + one `stw 0` from +0x1F0,
// 0x822EA3EC..0x822EA40C: 60 bytes, mbBoostBounce included, so not PlayerVehicleControls::
// Construct, which leaves it), VariableEventQueue<13312,16>::Construct(+0x22C), the payback
// pair (3 == E_PAYBACK_TYPE_COUNT, -1), the header-inline
// StatusInterface::Construct(+0x3644), EventQueue<AudioCarDataLoadedEvent,16>::Construct
// (+0x3C60), then the per-active-race-car clear through BurnoutConstants.h's checked operator++.
void
InputBuffer_PreScene::Construct()
{
    CgsModule::IOBuffer::Construct();
    mTimerStatusInterface.Clear();
    mCameraInput.Construct();
    std::memset(&mPlayerVehicleControls, 0, sizeof(mPlayerVehicleControls));
    mGameActionQueue.Construct();
    meActivePaybackType      = BrnNetwork::E_PAYBACK_TYPE_COUNT;   // == 3
    meActivePaybackAggressor = E_ACTIVE_RACE_CAR_INDEX_INVALID;
    mReplayStatusInterface.Construct();
    mAudioCarLoadedDataQueue.Construct();
    for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         leActiveRaceCarIndex++)
    {
        mabReceivedNetworkDriverControls[leActiveRaceCarIndex] = false;
        mabRaceCarColourIndexValid[leActiveRaceCarIndex]       = false;
        mau16RaceCarColourIndex[leActiveRaceCarIndex]          = 0;
        mabRaceCarPaintFinishIndexValid[leActiveRaceCarIndex]  = false;
        mau16RaceCarPaintFinishIndex[leActiveRaceCarIndex]     = 0;
        mabLostContactThisFrame[leActiveRaceCarIndex]          = false;
        mabRegainedContactThisFrame[leActiveRaceCarIndex]      = false;
        mabCarSelectStatus[leActiveRaceCarIndex]               = false;
        mabCarSelectStatusValid[leActiveRaceCarIndex]          = false;
    }
}

// ---- OutputBuffer_PostScene -------------------------------------------------

// =================================================================================================
// OutputBuffer_PostScene::Construct
//
// Every embedded queue must be really Constructed: RaceCarEntityModule::SendResetOnTrackRequests
// AddEvents a ResetOnTrackRequest into this buffer, and a queue whose mpEvents was never pointed
// at its inline storage fires `mpEvents != NULL` (CgsBaseEventQueue.h:35).
// ⭐ A memset IS NOT A CONSTRUCT -- zeroing a queue is not constructing it, and it LOOKS like
// initialisation. An unconstructed buffer is invisible until something puts data in it.
//
// Console body (r31 == this; the pseudocode types it float*, so the displacements below are the
// float indices x4):
//   0x822EA678  *this = 1                                    IOBuffer::Construct
//   +4          VariableEventQueue<16384,16>::Construct       mSceneCoarseQueryQueue
//   +16416      InEventLineTestFine<256>::Construct          mSceneFineLineTestQueue
//   +32816      ResetOnTrackRequest<128>::Construct          mAIModuleRequestInterface  ⭐
//   +34880      CreateRivalInTrafficSystemEvent<34>::Construct  \ both inside
//   +36528      RemoveRivalFromTrafficSystemEvent<34>::Construct/ mRaceCarToTrafficInterface
//   +36576      muFlags = 0 ; +36580 mfShowtimeTrafficDensityScale = 1.0f
// The offsets close exactly on the committed member sizes (4 + 16400 -> 16416;
// + 16400 -> 32816; + 16 + 128*16 -> 34880), which is what identifies each leg.
//
// COMPLETE as of the scene-query bridge wave: every leg above now has a by-name expression, so
// the zero-fill the retired gate left behind is gone with it. The last one to land was
// mRaceCarToTrafficInterface -- its Construct is the two rival-queue Constructs plus the flag
// word and the density scale, and the scale's initial value is 1.0f, which the memset was
// quietly leaving at 0.0f for the showtime traffic-density publish.
// =================================================================================================
void
OutputBuffer_PostScene::Construct()
{
    CgsModule::IOBuffer::Construct();                                   // console *this = 1

    // Console +4 / +16416 -- the two scene-query staging queues the post-scene bridge drains.
    mSceneCoarseQueryQueue.Construct();
    mSceneFineLineTestQueue.Construct();

    // ⭐ Console +32816 -- the one the reset-on-track pump posts into every time a crashed
    // car asks to be put back.
    mAIModuleRequestInterface.GetResetOnTrackRequestQueue()->Construct();

    // Console +34880 / +36528 / +36576 / +36580 -- the two rival queues, the flag word and the
    // showtime density scale, all inlined on the console as this interface's own Construct.
    mRaceCarToTrafficInterface.Construct();
}


// :374 -- the write-side twin. No out-of-line console emission (the producers reach the seat
// through the module's own write path), so no lock tripwire is attested for it.
OutputBuffer_PostScene::SceneCoarseQueryQueue*
OutputBuffer_PostScene::GetSceneCoarseQueryQueue()
{
    return &mSceneCoarseQueryQueue;
}

// (R, :376) -- read-lock tripwire ("Not locked for reading") then return the member seat
// (console +16416). Sole consumer: WorldModule::BridgeRaceCarModuleToSceneModule_PostScene.
const OutputBuffer_PostScene::SceneFineLineTestQueue*
OutputBuffer_PostScene::GetSceneFineLineTestQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 385);
    return &mSceneFineLineTestQueue;
}

// X360 0x822B5560 (W, :377) -- the write-side twin, emitted out of line on the console (crash parity
// FX-GEOMETRIC, 2026-09-24: this seat had no tripwire until its producer landed). `lbz 0(r28) ;
// rlwinm 29,31,31` (status >> 3 & 1, the write-lock bit) `; bne` past BeginAssert / FireAssert(
// 0x82006294 "Not locked for writing\n", BrnRaceCarEntityModuleIO.h, `li r5, 0x182` == :386) /
// EndAssert, then `addi r3, r28, 0x4020` (+16416). Sole caller: PlaceOnTrackManager::PostSceneUpdate
// @0x822D33D4 (the only xref in the ARTIST export), inside RaceCarEntityModule::PostSceneUpdate's
// LockForWrite.
OutputBuffer_PostScene::SceneFineLineTestQueue*
OutputBuffer_PostScene::GetSceneFineLineTestQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 386);
    return &mSceneFineLineTestQueue;
}


// ---- InputBuffer_PrePhysics -------------------------------------------------

// X360 0x822B5A48 (R, DWARF :430 / X360 baked line 439) -- const PostScene
// traffic->racecar accessor (+212212). That address is a HOLE in the .ida-exports dump;
// it is the one remaining 0xA8 slot between 0x822B59F8 (line 436) and 0x822B5AA0
// (line 442, GetControllerActive @byte 212213), and +212212 is the single byte in front
// of mbControllerActive -- i.e. mTrafficToRaceCarInterface_PostScene's 1-byte payload.
// (Was cited as 0x822B5950, which is GetScoringInterface -- same +9 skew.)
const InputBuffer_PrePhysics::TrafficToRaceCarInterface_PostScene*
InputBuffer_PrePhysics::GetTrafficToRaceCarInterface_PostScene() const
{
    CGS_ASSERT(IsBufferLockedForReading(), "Not locked for reading");
    return &mTrafficToRaceCarInterface_PostScene;
}

// ⭐ X360 0x822B5950 (R, DWARF :424 / X360 baked line 433) -- const scoring accessor
// (X360 tail `addis r3, r28, 3 ; addi r3, r3, 0x31A0` == this + 209312 == &mScoringInterface).
// LANDED 2026-08-11 (player-input wave): it was declaration-only, and
// RaceCarEntityModule::ProcessPlayerVehicleInput @0x82300494 is its first caller (the
// online-race catch-up arm asserts on it by name -- "lpInput->GetScoringInterface()").
// The +9 PS3-DWARF-line vs X360-baked-line skew this file documents above is what identifies
// it: baked 433 - 9 == DWARF :424, the const GetScoringInterface. (The comment on the
// TrafficToRaceCarInterface_PostScene member in the header still cites 0x822B5950; that
// citation is the pre-correction one and this body is the offset-proven owner of the address.)
// (BODY NOT HERE: the byte-identical definition already lives in the mounted
// BrnRaceCarEntityModuleIO_PreSceneAccessors.cpp:94 with the same +9-skew correction --
// a second copy landed here 2026-08-11 and was deleted by the conductor on the LNK2005.)

// ---- OutputBuffer_PrePhysics ------------------------------------------------

// ============================================================================================
// ⛔⛔ MISATTRIBUTION CORRECTED 2026-08-10 (pre-physics bridge wave).
//
// This block used to read "X360 0x8279E070 (R, :482) -- const game-event queue accessor" over
// GetGameEventQueue() const. It is WRONG, and the proof is the returned offset:
//     0x8279E070   addis r3, r28, 2 ; addi r3, r3, 0x2B70   ->  this + 142192
// and 142192 is mVehicleDriverInterface -- the offset this class's own Construct comment names
// (`VehicleDriverInputInterface::Construct(+142192)`). mGameEventQueue lives at +149312.
//
// The five READ-lock accessors of this buffer (all five test `extrwi r11,r11,1,27` and carry
// "Not locked for reading"), keyed by the ONLY reliable discriminator -- the offset returned --
// and cross-read against the DecFIGS DWARF member order (mVehicleInputInterface /
// mVehicleDriverInterface / mVehicleEffectsInterface / mPlayerResetInterface / mGameEventQueue):
//     0x8279DFC8 -> +16      GetVehicleInputInterface()   const
//     0x8279E070 -> +142192  GetVehicleDriverInterface()  const     <- was called GameEventQueue
//     0x8279E118 -> +147488  GetVehicleEffectsInterface() const
//     0x8279E1C0 -> +149280  GetPlayerResetInterface()    const
//     0x8279E268 -> +149312  GetGameEventQueue()          const     <- the real one
//
// ⚠️ WHY THIS WAS EASY TO GET WRONG, recorded so the next reader does not repeat it: the
// `:470/:473/:476/:479/:482` annotations in the header are **PS3 DWARF** declaration lines, and
// the X360 bodies' baked __LINE__ values for the same five accessors are 479/482/485/488/491 --
// a uniform +9. Matching on the line number therefore names the accessor exactly three
// const/non-const pairs too late. (The PhysicsModuleIO::InputBuffer block a few files over
// matches its DWARF lines EXACTLY, 276/279/282/302, which is why the drift went unnoticed.)
// ---- InputBuffer_PostPhysics ------------------------------------------------

// ⚠️ ADDRESS PIN for the const getters below. The six out-of-line const getters are, by
// returned offset, 0x822B5F48/+16, 0x822B5FF0/+27680, 0x822B6098/+848624, 0x822B6140/+868400,
// 0x822B61E8/+879392 and 0x822B6290/+879408 -- exactly the member order below. Full proof
// (offsets, layouts, the 522/525/531/534/537/540 assert-line ladder) is in the header's banner.
// Attributions that omit 0x822B6098 or 0x822B61E8 slide every later address one-to-two rungs.

// ---- OutputBuffer_PostPhysics -----------------------------------------------
//
// The accessors of this buffer are ten read / write pairs in DWARF's order (BrnRaceCarEntityModuleIO.h :563..:591, three
// lines apart). ARTIST keeps an out-of-line copy of each, every one a streamed lock assert on the header's path with the
// declaration line + 9 (the same skew as the other post-physics buffers), then `addi r3, this, <member>`:
//
//   member (this + offset)                 DWARF R / W    baked R / W     ARTIST R          ARTIST W
//   mResourceRequestInterface    +4        :563 / :564    572 / 573       0x8279E528        0x822B6338
//   mSceneInputInterface         +8224     :566 / :567    575 / 576       0x8279E5D0        0x822B63E0
//   mDirectorVehicleInputInterface +826992 :569 / :570    578 / 579       0x8279E678        0x822B6488
//   mActiveRaceCarOutputInterface +827808  :572 / :573    581 / 582       0x8279E720        0x822B6530
//   mGlobalRaceCarOutputInterface +838288  :575 / :576    584 / 585       0x8279E7C8        0x822B65D8
//   mReplayActiveRaceCarOutputInterface +840704 :578 / :579 587 / 588      0x8279E870        0x822B6680
//   mReplayGlobalRaceCarOutputInterface +851184 :581 / :582 590 / 591      (no copy)         0x822B6728
//   mGameEventQueue              +853600   :584 / :585    593 / 594       0x8279E918        0x822B67D0
//   mReplayRequestInterface      +855152   :587 / :588    596 / 597       0x8279E9C0        0x822B6878
//   mVehicleInputInterface       +855200   :590 / :591    599 / 600       (no copy)         0x822B6920
//
// Both resource-request / scene-input pairs are 164 B (one `addi`), the rest 168 B (`addis` + `addi`).

// ---- InputBuffer_GenerateDispatchLists --------------------------------------

// ============================================================================
// Wave 6 accessors (23 funcs) -- the Set*/Get* bodies the X360 build emitted
// out-of-line for the RaceCarEntityModuleIO input buffers. Verified against
// BURNOUT_X360_ARTIST.XEX. The two InputBuffer_PostScene setters reproduce the
// X360 rodata trailing "\n" on their write-lock asserts (verifier correction);
// the rest follow the sibling-body convention already in this file.
// ---- InputBuffer_PreScene ---------------------------------------------------

// X360 0x822B4AE0 (R, :157) -- const camera-input accessor (IDA "GetCam").
// Returns &mCameraInput (this+0x90).
const BrnDirector::Camera::Camera*
InputBuffer_PreScene::GetCameraInput() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 157);
    return &mCameraInput;
}

// ---- ADDITIVE GROW (2026-08-11, WorldBridgeInputToEntityModules mount) -------
// The four remaining out-of-line InputBuffer_PreScene mutators that bridge drives.
// Every one is the family shape: write-lock assert (status>>3 &1, "Not locked for
// writing", the X360 baked line of this buffer's own header) then the member write.

// ---- InputBuffer_PostScene --------------------------------------------------

// ====================================================================================
// InputBuffer_PostScene::Construct   X360 0x822EA5E8   [crash exit 2026-08-25]
//
//   *this = 1                                       -- IOBuffer::Construct (the status bit)
//   RaceCarCrashCompleteEvent_10_::Construct(this+8) -- mCrashInterface's event queue
//   then the inlined TrafficToRaceCarInterface_PreScene init over this+192..this+732
//   (the 7 `std 0x700000000` bit-array words, the two Array counts, the stompee count, the
//    static-vehicle count and the four 0.0f distances) -- i.e. that interface's own Construct,
//   which is header-inline in BrnTrafficToRaceCarInterface.h (DWARF h:82).
//
// ⭐⭐ THIS WAS MISSING, AND IT WAS THE SECOND HALF OF THE SAME DEFECT AS THE CRASH IO BUFFERS'.
// The buffer's Construct() call from CgsIOBufferStack::CreateIOBuffer<T> bound to the BASE
// CgsModule::IOBuffer::Construct, so mCrashInterface's EventQueue had mpEvents == nullptr.
// It was harmless for as long as SetCrashInterface's SOURCE was always empty -- which it was,
// because the crash module was inert. The FIRST frame this wave posted a real
// RaceCarCrashCompleteEvent, SetCrashInterface's Clear()+Append() wrote through the null and the
// process took an access violation inside memcpy.
// ⚠️ MEASURED: "access violation WRITING 0x0" at
//   memcpy +0x131 <- InputBuffer_PostScene::SetCrashInterface +0xEE
//                 <- WorldModule::EntityModulePostSceneUpdate
// immediately after the log line "[crash-exit] CRASH COMPLETE posted for active race car 0".
// ⭐ The general shape, twice in one wave: AN UNCONSTRUCTED BUFFER IS INVISIBLE UNTIL SOMETHING
// FINALLY PUTS DATA IN IT. Un-gating a producer is what creates the fault, not what reveals it.
void
InputBuffer_PostScene::Construct()
{
    // DWARF BrnRaceCarEntityModuleIO.cpp:118: IOBuffer::Construct, CrashIO::RaceCarOutputInterface::
    // Construct (header-inline: its queue's Construct, then Clear -- the console's `stw 0, 8(queue)`
    // at 0x822EA624) and TrafficToRaceCarInterface_PreScene::Construct (header-inline, DWARF h:82).
    CgsModule::IOBuffer::Construct();
    mCrashInterface.Construct();
    mTrafficToRaceCarInterface_PreScene.Construct();
}

// X360 0x827BAF30 (W, :347): SetTrafficToRaceCarInterface_PreScene is header-inline (BrnRaceCarEntityModuleIO.h).

// ---- InputBuffer_PrePhysics -------------------------------------------------

// X360 0x822EA6F0 (DWARF BrnRaceCarEntityModuleIO.cpp:153..178): IOBuffer status, PotentialContact<2048>::Construct(+16),
// VariableEventQueue<32768,16>::Construct(+163872) [mSceneResultQueue], the AI result interface's Constructs
// (ResetOnTrackResult<128> at +0x30030, PlaceOnTrackRequest<128> at +0x31840), TakedownEvent<8>::Construct(+208976),
// `memset(+0x331A0, 0, 0xAB0)` (mScoringInterface, 2736 B), OnlineScoringOutputInterface::Clear (the eight maOnlineAwards
// words at +0x33C70 set to -1) and the two trailing flag bytes (+0x33CF5 / +0x33CF6).
void
InputBuffer_PrePhysics::Construct()
{
    CgsModule::IOBuffer::Construct();
    mPotentialContactQueue.Construct();
    mSceneResultQueue.Construct();
    mAIModuleResultInterface.Construct();
    mTakedownEventQueue.Construct();
    std::memset(&mScoringInterface, 0, sizeof(mScoringInterface));
    mOnlineScoringInterface.Clear();
    mbControllerActive = false;
    mbInHardStopCamera = false;
}

// ---- ADDITIVE GROW (2026-08-11, WorldBridgeInputToEntityModules mount) -------
// The five remaining out-of-line InputBuffer_PrePhysics mutators that bridge drives.
// The console offsets they touch pin the tail of this buffer end-to-end and agree with
// the member list: mTakedownEventQueue @+208976 (336 B) -> mScoringInterface @+209312
// (2736 B) -> mOnlineScoringInterface @+212048 (164 B) ->
// mTrafficToRaceCarInterface_PostScene @+212212 (1 B) -> mbControllerActive @+212213 ->
// mbInHardStopCamera @+212214.

// ---- InputBuffer_PostPhysics ------------------------------------------------

// =================================================================================================
// X360 0x822EA838 (47 insns, DWARF :510) -- InputBuffer_PostPhysics::Construct.
//
// ⛔ Every event queue the publish leg writes must be Constructed here.
// BridgePhysicsModuleToRaceCarModule_PostPhysics's VehicleManagerOutputInterface::operator=
// Clear()s and Append()s each destination queue; an un-Constructed queue (mpEvents null,
// miMaxLength 0) fires "Base event queue overflow" (CgsBaseEventQueue.h:122) and then AVs in
// memcpy through the null mpEvents.
//
// The console body, decoded (r29 == this, r30 == this + 0x10 == &mVehicleOutputInterface):
//   0x822EA854  stb 1, 0(this)                       -- IOBuffer::Construct
//   0x822EA850..0x822EA88C  VehicleOutputInterface::Construct INLINED over +0x10: the traffic-state
//               queue (+0x2620), the impact queue (+0x2310), the game-event VariableEventQueue
//               <1536,16> (+0x65F0), then `std 0` over the used-cars bitset (+0) and five `stb 0`
//               over the aggressive-driving flags (+0x6C00..+0x6C04). That IS the committed
//               VehicleOutputInterface::Construct, so it is called by name.
//   0x822EA88C  VehicleManagerOutputInterface::Construct(this + 0x6C20)
//   0x822EA894  InSceneUpdateInterface::Construct(this + 0x74A0)    == mSceneInputInterface
//   0x822EA8A4..0x822EA8C8  DeformationOutputInterfaceForEntityModules::Construct INLINED over
//               this + 848624: both queue Constructs, then its Clear's five zero stores
//   0x822EA8CC  DeformationOutputInterface::Construct(this + 868400)
//   0x822EA8D8  ContactSpyInterface::Construct(this + 879392)
//   0x822EA8E4  AIRaceCarInterface::Construct INLINED over this + 879408: two `std 0` at +0x460/+0x468
// =================================================================================================
void
InputBuffer_PostPhysics::Construct()
{
    CgsModule::IOBuffer::Construct();
    mVehicleOutputInterface.Construct();
    mVehicleManagerOutputInterface.Construct();
    mSceneInputInterface.Construct();
    mDeformationOutputInterfaceForEntityModules.Construct();
    mDeformationOutputInterface.Construct();
    mContactSpyInterface.Construct();
    mAIRaceCarInterface.Construct();
}

}
}

#undef CGS_ARTIST_FILE
