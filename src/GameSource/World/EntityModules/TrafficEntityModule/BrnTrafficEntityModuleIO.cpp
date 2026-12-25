#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.h"
#include <cstddef>   // offsetof
#include <cstring>   // std::memcpy (InputBuffer_PostScene::SetActiveRaceCarOutputInterface)
#define CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULEIO "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\BrnTrafficEntityModuleIO.h"
// BrnTrafficIO IO-buffer bodies, from BURNOUT_X360_ARTIST.XEX. Each accessor tests its lock bit
// (read = bit 4, write = bit 3) and returns the member by name; the console offsets in the
// comments are provenance for which member, never arithmetic in the body.

namespace BrnTraffic
{
namespace BrnTrafficIO
{

    // ========================================================================
    // OutputBuffer_PostPhysics accessors. The lock assertions preserve the ARTIST messages.
    // ========================================================================
    void OutputBuffer_PostPhysics::_AssertLayout()
    {
        CGS_STATIC_ASSERT((sizeof(SceneInputInterface) > 800000),
                          "ARTIST post-physics scene interface extent");
        CGS_STATIC_ASSERT((sizeof(ReplayRequestInterface) == 44),
                          "ARTIST traffic replay requests contain eleven pointers");
        CGS_STATIC_ASSERT((offsetof(OutputBuffer_PostPhysics, mReplayRequestInterface) == 834784),
                          "ARTIST traffic replay requests at +834784");
        CGS_STATIC_ASSERT((offsetof(OutputBuffer_PostPhysics, mGuiEventQueue) == 834828),
                          "ARTIST traffic GUI queue at +834828");
        CGS_STATIC_ASSERT((sizeof(OutputBuffer_PostPhysics) == 0xD3D20),
                          "ARTIST traffic post-physics output extent");
    }

    // X360 0x82761908, store for store -- run by CreateIOBuffer<OutputBuffer_PostPhysics>
    // @0x827B79D0, which allocates 0xD3D20 == 867,616 bytes. Three members have no Construct call
    // of their own and reach the console as raw zero stores: mTrafficSoundOutputInterface's
    // leading halfword, the array count inside mTrafficDirectorOutputInterface, and the whole
    // 44-byte mReplayRequestInterface. 0x82761908 has no per-address JSON under .ida-exports/, an
    // export-run gap rather than a missing function.
    void OutputBuffer_PostPhysics::Construct()
    {
        CgsModule::IOBuffer::Construct();               // stb 1, 0(this)
        mCrashTrafficInputInterface.Construct();        // +8
        mNetworkInterface.Construct();                  // +0xDA0  (3488)

        // CreateIOBuffer does not zero-fill, so without the next two stores these regions keep
        // whatever the IO stack's previous tenant left.
        //
        //   0x82761938  sth r29,0xE30(r31)   -- +3632 == mTrafficSoundOutputInterface's
        //                                       leading mu16EntityCount. A halfword store of
        //                                       the count only; the 32 entity records are NOT
        //                                       cleared.
        mTrafficSoundOutputInterface.mu16EntityCount = 0;
        //   0x8276193C  stw r29,0x2650(r31)  -- +9808 == mTrafficDirectorOutputInterface
        //                                       (+6208) + 16 (its array) + 32*112 (its
        //                                       records) == the Array<TrafficDirectorEntity,32>
        //                                       miCount word, i.e. the INLINED
        //                                       maActiveEntityArray.Construct(). The interface's
        //                                       own mu16EntityCount (+0) is NOT stored.
        mTrafficDirectorOutputInterface.GetTrafficDirectorEntityArray().Construct();

        mGameEventQueue.Construct();                    // +0x2660 (9824)
        mSceneInputInterface.Construct();               // +0x2C70 (11376)
        mResourceRequestInterface.Construct();          // +0xCAB90 (830672)

        // ARTIST 0x82761964–0x8276197C clears the eleven serialiser slots.
        mReplayRequestInterface.Construct();

        mTrafficTypeResponseQueue.Construct();          // +0xCAAC0 (830144)
        mGuiEventQueue.Construct();                     // +0xCBD0C (834828)
    }

    // TrafficDirectorOutputInterface::GetTrafficDirectorEntityArray (DWARF h:98) is header-inline now (no out-of-line copy).

    // ========================================================================
    // InputBuffer_PreScene (full DWARF layout; batch 0x82710B30 / 0x8279FAD8 /
    // 0x8279FBE8 / 0x8279FCA0 / 0x827ACD28). The setters reverse the X360 XMemCpy /
    // field-copy into the embedded members' operator=; the getter returns &member.
    // ========================================================================
    void InputBuffer_PreScene::_AssertLayout()
    {
        // Only offsets of pointer-free / pre-pointer members are safely assertable on the 64-bit
        // host. mTimerStatusInterface (@4) and mActiveRaceCarOutputInterface (@64) precede any host-
        // widening pointer payload, so they hold. mGlobalRaceCarOutputInterface (@10544) and
        // mTrafficNetworkInputInterface (@12960) sit AFTER RCEntityActiveRaceCarOutputInterface's
        // ResourceHandle/WorldMap2D pointers, which widen to 8 bytes on the LLP64 gate host and push
        // those console offsets off -- so they are NOT asserted here (they are pinned to the X360 XEX
        // by the XMemCpy(0x28F0)/XMemCpy(0x970) sizes the setters reverse). Per the layout rule: drop
        // the drifting assert rather than repad the 32-bit interior.
        CGS_STATIC_ASSERT((offsetof(InputBuffer_PreScene, mTimerStatusInterface)         == 4),  "mTimerStatusInterface @4");
        CGS_STATIC_ASSERT((offsetof(InputBuffer_PreScene, mActiveRaceCarOutputInterface) == 64), "mActiveRaceCarOutputInterface @64");
    }

    // X360 0x8279FAD8: SetTimerStatusInterface. Write-lock (status bit 3), then copy the source
    // timer status into mTimerStatusInterface (this+4). The X360 body copies field-for-field in two
    // 6-field blocks (word@0, float@4, float@8, byte@0xC, word@0x10, float@0x14 -- at base and
    // base+0x18): that is CgsSystem::TimerStatusInterface::operator= (two CgsSystem::TimerStatus,
    // 24B each, 48B total), NOT a raw 48-byte memcpy (which would drag the bool's trailing pad).
    // DWARF :151 (param const CgsSystem::TimerStatusInterface*).
    void InputBuffer_PreScene::SetTimerStatusInterface(
        const CgsSystem::TimerStatusInterface* lpTimerStatusInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 155);
        mTimerStatusInterface = *lpTimerStatusInterface;
    }

    // X360 0x8279FBE8: SetActiveRaceCarOutputInterface. Write-lock (status bit 3), then
    // XMemCpy the 10480-byte race-car output payload into mActiveRaceCarOutputInterface (this+0x40).
    // The X360 XMemCpy(this+0x40, src, 0x28F0) is the flat member copy == the committed
    // RCEntityActiveRaceCarOutputInterface::operator= (mirrors UpdateOutputBuffer::
    // SetActiveRaceCarOutputInterface). DWARF :154; element type RCEntityActiveRaceCarOutputInterface.
    void InputBuffer_PreScene::SetActiveRaceCarOutputInterface(
        const ActiveRaceCarOutputInterface* lpInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 158);
        mActiveRaceCarOutputInterface = *lpInterface;
    }

    // X360 0x8279FCA0: SetGlobalRaceCarOutputInterface. Write-lock (status bit 3), then
    // XMemCpy the 2416-byte global race-car output payload into mGlobalRaceCarOutputInterface
    // (this+0x2930). XMemCpy(this+0x2930, src, 0x970) == the flat member copy modelled as the
    // committed RCEntityGlobalRaceCarOutputInterface::operator=. DWARF :157.
    void InputBuffer_PreScene::SetGlobalRaceCarOutputInterface(
        const GlobalRaceCarOutputInterface* lpInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 161);
        mGlobalRaceCarOutputInterface = *lpInterface;
    }

    // X360 0x82761538, store for store -- run by CreateIOBuffer<InputBuffer_PreScene> @0x827B8800
    // (the PC had no Construct here, so CreateIOBuffer ran the bare IOBuffer::Construct and left the
    // network hull queue unbound: SetTrafficNetworkInputInterface below would Append a peer's hull
    // activations through whatever mpEvents the IO stack's previous tenant left).
    //   stb 1, 0(this)                                  IOBuffer::Construct
    //   bl ActivateHullEvent,8>::Construct(this+0x32A0) ; stb 0, 0x6C(+0x32A0)   the network interface
    //   bl TimerStatusInterface::Clear(this+4)
    //   bl RCEntityActiveRaceCarOutputInterface::Clear(this+0x40)
    //   bl RCEntityGlobalRaceCarOutputInterface::Clear(this+0x2930)
    //   bl ActivateHullEvent,8>::Construct(this+0x32A0) ; stb 0, 0x6C(+0x32A0)   ... and again
    // The network interface is constructed TWICE, first and last; both are reproduced. Its Construct
    // is the queue's Construct plus mbDiverged = false, exactly the pair each stanza stores.
    // mfTimeOfDay_Seconds is not touched (the world stores it every frame).
    void InputBuffer_PreScene::Construct()
    {
        CgsModule::IOBuffer::Construct();
        mTrafficNetworkInputInterface.Construct();
        mTimerStatusInterface.Clear();
        mActiveRaceCarOutputInterface.Clear();
        mGlobalRaceCarOutputInterface.Clear();
        mTrafficNetworkInputInterface.Construct();
    }

    // X360 0x827ACD28: SetTrafficNetworkInputInterface. Write-lock (status bit 3). r31 = this+0x32A0
    // (&mTrafficNetworkInputInterface, whose mActivateHullQueue is at offset 0). `stw 0,8(r31)`
    // zeroes the queue's miLength (BaseEventQueue::miLength @+8) == Clear(); then Append merges the
    // source queue; then `lbz/stb 0x6C` copies mbDiverged (@ +0x6C, right after the 108-byte
    // EventQueue<ActivateHullEvent,8>). DWARF :160.
    void InputBuffer_PreScene::SetTrafficNetworkInputInterface(
        const TrafficNetworkInputInterface* lpTrafficNetworkInputInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 164);
        // The interface's implicit copy assignment (DWARF BrnWorldBridgesUnity lists its
        // operator= inlined): EventQueue::operator= (Clear + Append), then mbDiverged.
        mTrafficNetworkInputInterface = *lpTrafficNetworkInputInterface;
    }

    // ========================================================================
    // InputBuffer_PostScene (0x8279FEA8 / 0x827ACDE8). SetActiveRaceCarOutputInterface block-copies
    // the embedded race-car output interface; SetCrashTrafficOutputInterface clear-then-appends
    // each of the crash-traffic interface's two event queues.
    // These two keep the rodata's trailing "\n" in the lock message (the X360 string
    // aNotLockedForWr is "Not locked for writing\n"), unlike the other buffers in this file.
    // ========================================================================

    // BrnTraffic::BrnTrafficIO::InputBuffer_PostScene::SetActiveRaceCarOutputInterface @ 0x8279FEA8.
    // Write-lock (status bit 3), then block-copies the source active-race-car output interface into
    // the embedded member (X360 XMemCpy(this+0x670, src, 0x28F0) == a 10480-byte copy into
    // &mActiveRaceCarOutputInterface). Producer: WorldModule::BridgeRaceCarModuleToTrafficModule_PreScene.
    void InputBuffer_PostScene::SetActiveRaceCarOutputInterface(
            const InputBuffer_PostScene::ActiveRaceCarOutputInterface* lpInterface)
    {
        // The 1648 offset is load-bearing (the X360 memcpy dest is this+0x670); pinned so offsetof
        // can see the private member. sizeof(RCEntityActiveRaceCarOutputInterface) == 0x28F0 == 10480.
        CGS_STATIC_ASSERT((offsetof(InputBuffer_PostScene, mActiveRaceCarOutputInterface) == 1648),
                      "mActiveRaceCarOutputInterface @1648");
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 236);
        mActiveRaceCarOutputInterface = *lpInterface;   // header-inline operator=: XMemCpy (0x8279FF50)
    }

    // BrnTraffic::BrnTrafficIO::InputBuffer_PostScene::SetCrashTrafficOutputInterface @ 0x827ACDE8.
    // Write-lock (status bit 3), then refreshes the embedded crash-traffic output interface from the
    // source: for EACH of its two event queues the X360 zeroes miLength (@+8, i.e. Clear()) then
    // Appends the source queue's live events. queue1 = mCleanupTrafficEventQueue (this+8), queue2 =
    // mStartCrashingNetworkTrafficQueue (this+0x518). Producer: WorldModule::BridgeCrashModuleToTrafficModule_PostScene.
    void InputBuffer_PostScene::SetCrashTrafficOutputInterface(
            const InputBuffer_PostScene::CrashTrafficOutputInterface* lpInterface)
    {
        // mCrashTrafficOutputInterface is the first buffer member (X360 places it at this+8, right
        // after the 1-byte IOBuffer status). Pinned so the +8 base of both queues is exact.
        CGS_STATIC_ASSERT((offsetof(InputBuffer_PostScene, mCrashTrafficOutputInterface) == 8),
                      "mCrashTrafficOutputInterface @8");
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 233);

        // The implicit TrafficOutputInterface::operator= (the DWARF type declares none): each queue's
        // EventQueue::operator= (length store + BaseEventQueue::Append, CgsEventQueue.h:194) on the queue's
        // own this (ARTIST 0x827ACE84 `addi r31, r26, 8`, 0x827ACE98 `addi r3, r31, 0x510` before each store).
        mCrashTrafficOutputInterface = *lpInterface;
    }

    // ========================================================================
    // InputBuffer_PostPhysics -- the one getter this file owns. The rest live in the sibling TU
    // BrnTrafficEntityModuleIO_InputBuffer_Getters.cpp.
    // ========================================================================

    // ========================================================================
    // InputBuffer_PrePhysics (batch 0x827A9DE0 / 0x827A9E98 / 0x827A0158). The two queue setters
    // clear-then-append the source queue; the player-reset setter whole-struct copies the 32-byte
    // interface. Assert message drops the rodata's trailing \n per this file's buffer convention.
    // ========================================================================
    void InputBuffer_PrePhysics::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(InputBuffer_PrePhysics, mPotentialContactQueue) == 16),     "mPotentialContactQueue @16");
        CGS_STATIC_ASSERT((offsetof(InputBuffer_PrePhysics, mOverlapPairsQueue)     == 163872), "mOverlapPairsQueue @163872");
        CGS_STATIC_ASSERT((offsetof(InputBuffer_PrePhysics, mPlayerResetInterface)  == 199744), "mPlayerResetInterface @199744");
    }

    // X360 0x827A9DE0: write-lock; reset the queue then merge the source potential-contact queue
    // onto it. The X360 stores 0 to miLength (&mPotentialContactQueue+8) then forwards to
    // BaseEventQueue<PotentialContact>::Append.
    // X360 0x827615F8 (DWARF :274), store for store:
    //   stb 1,0(this)                                   IOBuffer::Construct (status = constructed)
    //   EventQueue<PotentialContact,2048>::Construct     this+0x10     mPotentialContactQueue
    //   EventQueue<OutOverlapPair,128>::Construct        this+0x28020  mOverlapPairsQueue
    //   VariableEventQueue<32768,16>::Construct          this+0x28C30  mSceneResultQueue
    //   stvx128 v0(zero) ; stb 0,0x10                    this+0x30C40  mPlayerResetInterface = {0, false}
    //   TrafficLightKnockDownEvent<32>::Construct        this+0x30C60  mPropToTrafficInterface queue 0
    //   TrafficLightRestoreEvent<80>::Construct          this+0x30CEC  mPropToTrafficInterface queue 1
    //
    // The last two legs are the two rings
    // WorldModule::BridgePropModuleToTrafficModule_PrePhysics @0x827AEA70 Clear()s and Append()s
    // every pre-physics frame. Without them mpEvents stays at whatever the IO stack's previous
    // tenant left and the first smashed traffic light writes events through a foreign pointer.
    // The mSceneResultQueue leg is the same trap one member earlier: a never-Constructed
    // VariableEventQueue asserts "Not Constructed" on its first AddEvent.
    void InputBuffer_PrePhysics::Construct()
    {
        CgsModule::IOBuffer::Construct();              // stb 1, 0(this)
        mPotentialContactQueue.Construct();            // +0x10
        mOverlapPairsQueue.Construct();                // +0x28020
        mSceneResultQueue.Construct();                 // +0x28C30
        mPlayerResetInterface.Clear();                 // the 16-byte zero splat + the bool byte
        mPropToTrafficInterface.Construct();           // +0x30C60 (knock-down) + +0x30CEC (restore)
    }

    void InputBuffer_PrePhysics::SetPotentialContactQueue(const PotentialContactQueue* lpPotentialContactQueue)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 282);
        mPotentialContactQueue = *lpPotentialContactQueue;   // EventQueue::operator= (DWARF CgsEventQueue.h:194): Clear + Append
    }

    // X360 0x827A9E98: write-lock; reset the queue then merge the source overlap-pair queue
    // onto it. The X360 stores 0 to miLength (&mOverlapPairsQueue+8) then forwards to
    // BaseEventQueue<OutOverlapPair>::Append (committed instantiation @0x827A6FE8, 24B stride).
    void InputBuffer_PrePhysics::SetOverlapPairsQueue(const OverlapPairsQueue* lpOverlapPairsQueue)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 285);
        mOverlapPairsQueue = *lpOverlapPairsQueue;   // EventQueue::operator= (DWARF CgsEventQueue.h:194): Clear + Append
    }

    // X360 0x827A0158: write-lock; copy the 32-byte race-car player-reset interface into the
    // buffer (the X360 does 4 QWORD load/store pairs -> a whole-struct assignment; the struct is
    // 32B: alignas(16) Vector3 mRestPos + bool, padded up).
    void InputBuffer_PrePhysics::SetPlayerResetInterface(const RCEntityPlayerResetInterface* lpPlayerResetInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 288);
        mPlayerResetInterface = *lpPlayerResetInterface;
    }

    // ========================================================================
    // OutputBuffer_PostScene extra accessors: the non-const scene coarse-query queue (0x82711118)
    // and the const traffic-AI interface (0x827A0008).
    //
    // The class's read/write ladder, read straight off the console asserts (bit 4 = read,
    // bit 3 = write; the header line each one names is the declaration it was inlined from):
    //   .h:256 R +4      0x8279FF60      .h:257 W +4      0x82711118
    //   .h:259 R +16416  0x827A0008      .h:260 W +16416  0x827111C0
    //   .h:262 R +63424  0x827A00B0      .h:263 W +63424  -- no body in the image (see below)
    // ========================================================================

    // Run by CreateIOBuffer<OutputBuffer_PostScene>. TrafficAIInterface::Construct is inlined
    // on the console (the +0x4020 halfword, the rival queue at +0x4020+0xB010 and the two array
    // counts at +0x4020+0xB708 / +0xB794). mTrafficToRaceCarInterface_PostScene is not touched.
    void OutputBuffer_PostScene::Construct()
    {
        CgsModule::IOBuffer::Construct();      // stb 1, 0(this)
        mSceneCoarseQueryQueue.Construct();    // +4
        mTrafficAIInterface.Construct();       // +0x4020
    }

    // X360 0x827A00B0 (asserts BrnTrafficEntityModuleIO.h:262, DWARF :258): read-lock tripwire
    // then `addis r3,this,1 ; addi r3,r3,-0x840` == this + 63424 == &mTrafficToRaceCarInterface_
    // PostScene (the member after the 47,008-byte mTrafficAIInterface at +16416). The tripwire is
    // the standard non-gating one: the console falls through and returns the member either way.
    //
    // Its ONE xref in the image is WorldModule::BridgeTrafficToRaceCar_PrePhysics @0x827A51F0
    // (`bl BrnTraffic__BrnTrafficIO__O` at 0x827A5258, whose r3 goes straight into
    // RaceCarEntityModuleIO::InputBuffer_PrePhysics::SetTrafficToRaceCarInterface_PostScene) --
    // i.e. this getter WAS the last unresolved external keeping that bridge's home TU,
    // World/Bridges/WorldBridgeEntityModulesToEntityModules.cpp, off the build list.
    const OutputBuffer_PostScene::TrafficToRaceCarInterface_PostScene*
    OutputBuffer_PostScene::GetTrafficToRaceCarInterface_PostScene() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_FILE, 262);
        return &mTrafficToRaceCarInterface_PostScene;
    }

    // ⛔ NO BODY FOR THE WRITE TWIN, AND THAT IS THE ATTESTED ANSWER, NOT A PARK.
    // OutputBuffer_PostScene::GetTrafficToRaceCarInterface_PostScene() (non-const, .h:263 /
    // DWARF :259) is DECLARED in the header and has NO out-of-line body anywhere in
    // BURNOUT_X360_ARTIST.XEX: a scan of all 30,096 exported functions for the pair
    // (`this + 63424`, "BrnTrafficEntityModuleIO.h") returns exactly one hit, 0x827A00B0 above.
    // It is a header inline the console never called, so the compiler emitted nothing for it --
    // unlike its five siblings, all six of whose bodies are enumerated in the ladder above.
    // Nothing in this tree calls it either (the only consumer is the const bridge path), so the
    // declaration stays declaration-only. Do NOT invent a body from the twin pattern: write one
    // only when a real caller appears, and cite that caller.

    // ========================================================================
    // OutputBuffer_PreScene accessors, laid out from Construct @0x82761790 plus the read-lock
    // ladder (baked lines 186 -> +16, 189 -> +818784, 192 -> +819328, a uniform +4 skew off the
    // DecFIGS declaration lines :182/:185/:188).
    // ========================================================================
    void OutputBuffer_PreScene::_AssertLayout()
    {
        // The two console offsets that ARE reproducible on the host: the scene interface is the
        // first member after the status pad (console +16), and the traffic->race-car block is the
        // 544-byte span BrnWorldModule.cpp's pre-scene snapshot copies.
        CGS_STATIC_ASSERT((offsetof(OutputBuffer_PreScene, mSceneInputInterface) == 16),
                      "mSceneInputInterface @16 (console; Construct calls "
                      "InSceneUpdateInterface::Construct(this+0x10))");
        CGS_STATIC_ASSERT((sizeof(OutputBuffer_PreScene::TrafficToRaceCarInterface_PreScene) == 544),
                      "the traffic->race-car pre-scene block is console [818784, 819328) == 544 B");
        // Everything after mSceneInputInterface drifts: the aggregate's 25 queues carry an 8-byte
        // mpEvents on the host where the console has 4, so its host sizeof exceeds the console's
        // 818768. Parity from here down is by named member and sequence.
    }

    // X360 0x82761790 -- run by CreateIOBuffer<OutputBuffer_PreScene> @0x827B6330. Store for
    // store: status byte; InSceneUpdateInterface::Construct(this+0x10); the 544-byte
    // traffic->race-car block zeroed (7 doublewords + four words + four flt_82001CC0 floats);
    // VariableEventQueue<131072,16>::Construct(this+0xC8080) and
    // EventQueue<InRemoveTriggerEvent,256>::Construct(this+0xE8090) -- i.e. the two queues of
    // mTriggerManagementInputInterface, in member order; then the count word of mPotentialScorees
    // (console +952096 == 951456 + 20 * 32).
    //
    // The 544-byte block's leg is TrafficToRaceCarInterface_PreScene::Construct(), which spells
    // the console's zero pattern field by field (7 doublewords of mSympatheticCrashers, the two
    // near-miss Array counts, miPotentialStompeeCount, muNearbyStaticVehicleCount, the four
    // flt_82001CC0 floats). Blanket-zeroing the block would also clear mPotentialStompees[8],
    // which the console leaves alone.
    void OutputBuffer_PreScene::Construct()
    {
        CgsModule::IOBuffer::Construct();                            // stb 1, 0(this)
        mSceneInputInterface.Construct();                            // +0x10
        mTrafficToRaceCarInterface_PreScene.Construct();             // the +0xC7E60 zero run
        mTriggerManagementInputInterface.Construct();                // +0xC8080 / +0xE8090
        mPotentialScorees.Construct();                                              // +0xE8720 count word
    }

    // ========================================================================
    // OutputBuffer_Prepare accessors.
    // ========================================================================
    void OutputBuffer_Prepare::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(OutputBuffer_Prepare, mSceneInputInterface) == 16),
                      "mSceneInputInterface @16 (console; Construct @0x82761740 calls "
                      "InSceneUpdateInterface::Construct(this+0x10))");
        // No offsetof pin on mResourceRequestInterface: the member ahead of it is the real
        // 25-queue aggregate, whose host sizeof exceeds the console's 818,768 because each queue
        // carries an 8-byte mpEvents. What survives is the relation that matters:
    }

    // X360 0x82761740 -- run by CreateIOBuffer<OutputBuffer_Prepare> @0x827B5C70. Store for
    // store: status byte; InSceneUpdateInterface::Construct(this+0x10);
    // VariableEventQueue<4096,16>::Construct(this+0xC7E60) then ::Clear on the same address --
    // i.e. mResourceRequestInterface, Constructed then Cleared, exactly as the console does.
    void OutputBuffer_Prepare::Construct()
    {
        CgsModule::IOBuffer::Construct();      // stb 1, 0(this)
        mSceneInputInterface.Construct();      // +0x10
        mResourceRequestInterface.Construct(); // +0xC7E60 (818784); the inline is the queue's Construct+Clear pair
    }

    // ========================================================================
    // OutputBuffer_PrePhysics. The header banner has the layout witnesses.
    // ========================================================================

    // @0x827618A0 (DWARF :307). Without this the buffer inherits
    // CgsModule::IOBuffer::Construct and every embedded queue's mpEvents stays NULL, which kills
    // BridgeEntityModulesToPhysicsModule_PrePhysics on "mpEvents != NULL" the moment it merges
    // the three interfaces. 25 X360 instructions, read verbatim; every member reached by name,
    // not by the console offsets the comments record:
    //   0x827618B8  stb  1, 0(this)                          -- IOBuffer::Construct (status = 1)
    //   0x827618BC  bl   VehicleInputInterface::Construct     (this+16)
    //   0x827618CC  bl   CreateAirRamEvent<20>::Construct     (this+142192)  \  == the effects
    //   0x827618D4  bl   CreateSpinEvent<10>::Construct       (this+143488)  /     interface
    //   0x827618E4  stw  0, 8(this+142192) ; stw 0, 0x518(this+142192)  -- the two queue lengths
    //   0x826718EC  bl   VehicleDriverInputInterface::Construct(this+143984)
    //   0x827618F8  stbx 0, this, 0x24720                     -- mbPlayingShowtime = false
    // The two explicit length stores are what VehicleEffectsInputInterface::Construct's two queue
    // Constructs already do (EventQueue::Construct writes mpEvents and clears miLength); the X360
    // emits them separately because it inlined both Constructs and kept the redundant zeroing.
    // Calling the named Construct reproduces the end state exactly.
    void OutputBuffer_PrePhysics::Construct()
    {
        CgsModule::IOBuffer::Construct();

        mVehicleInputInterface.Construct();
        mVehicleEffectsInterface.Construct();
        mVehicleDriverInterface.Construct();

        mbPlayingShowtime = false;
    }

    // X360 0x827A0420 (:313): read-lock; return &mVehicleEffectsInterface (this + 142192).
    const OutputBuffer_PrePhysics::VehicleEffectsInputInterface* OutputBuffer_PrePhysics::GetVehicleEffectsInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 317);
        return &mVehicleEffectsInterface;
    }

    // (:314): write-lock; return &mVehicleEffectsInterface (this + 142192).
    OutputBuffer_PrePhysics::VehicleEffectsInputInterface* OutputBuffer_PrePhysics::GetVehicleEffectsInterface()
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing\n");
        return &mVehicleEffectsInterface;
    }

    // ========================================================================
    // The PRE-DISPATCH pair -- the traffic render seam. The header's pre-dispatch banner
    // carries the allocator/Construct/Clear attestation for both interiors.
    // ========================================================================

    void InputBuffer_PreDispatch::_AssertLayout()
    {
        // Pointer-invariant pins only. Every member here is pointer-free, so the console's spans
        // survive to x64 and can be pinned as facts about the types, not as X360 byte offsets.
        CGS_STATIC_ASSERT((sizeof(CgsSceneManager::EntityId) == 4),
                      "EntityId is one packed 32-bit handle on both platforms");
        CGS_STATIC_ASSERT((sizeof(CgsContainers::Array<CgsSceneManager::EntityId, 650u>) == 650 * 4 + 4),
                      "Array<EntityId,650> is 650 elements plus the trailing live-count word -- "
                      "the console's Construct @0x8275CEE8 zeroes that word at +2632, i.e. 2600 "
                      "bytes past the +32 the elements start at");
        CGS_STATIC_ASSERT((sizeof(Vector3) == 16),
                      "mCameraPosition is the 16-byte vector Construct stores with a single "
                      "stvx128 at this+16");
        CGS_STATIC_ASSERT((offsetof(InputBuffer_PreDispatch, maTrafficEntityIds)
                        - offsetof(InputBuffer_PreDispatch, mCameraPosition) == 16),
                      "maTrafficEntityIds follows mCameraPosition immediately (console +16 -> +32)");
    }

    // X360 0x8275CEE8 -- run by CreateIOBuffer<InputBuffer_PreDispatch> @0x827B7250
    // (which allocates 0xA50 == 2640 bytes). Store for store:
    //   stb  1,     0(this)     -- IOBuffer::Construct (status = constructed)
    //   stw  0,  0xA48(this)    -- maTrafficEntityIds' live-count word (+2632)
    //   stvx v0(0), this+16     -- mCameraPosition = the zero vector
    // The console's order is status, count, vector; the vector store is last only
    // because its {0,0,0,0} had to be built on the stack first.
    void InputBuffer_PreDispatch::Construct()
    {
        CgsModule::IOBuffer::Construct();   // stb 1, 0(this)

        // DWARF (BrnTrafficEntityModuleIO.cpp, InputBuffer_PreDispatch::Construct) inlines
        // Array<EntityId,650>::Construct and the Vector3(x, y, z) constructor: ARTIST builds
        // the zero vector in memory (three stfs 0.0f + stw 0 of W, 0x8275CEF8..0x8275CF10).
        maTrafficEntityIds.Construct();     // stw 0, 0xA48(this)
        mCameraPosition = Vector3(0.0f, 0.0f, 0.0f);
    }

    // DWARF :442. The console inlines it (no exported symbol); "clear" for this
    // buffer is the same single store Construct makes -- the visible-entity list
    // back to empty. The camera position is deliberately NOT touched: Construct
    // is what seeds it, and every producer overwrites it in the same breath.
    void InputBuffer_PreDispatch::Clear()
    {
        maTrafficEntityIds.Clear();
    }

    // (No SetVisibleEntities / SetCameraPosition: DWARF declares only Construct() and Clear() and
    // two public members; WorldModule::GenerateDispatchLists @0x827D1CE8 writes both members
    // itself between Construct() and its LockForRead(), the array as a 0xA2C-byte memcpy at +0x20
    // and the position as one stvx128 at +0x10.)

    void OutputBuffer_PreDispatch::_AssertLayout()
    {
        // POINTER-INVARIANT ONLY -- VehicleRenderInfo is {u32, f32, 4-byte enum}.
        CGS_STATIC_ASSERT((sizeof(BrnTraffic::VehicleRenderInfo) == 12),
                      "VehicleRenderInfo is 12 bytes (Array<VehicleRenderInfo,64>::Append "
                      "@0x8270A148 copies three dwords at a 12-byte stride)");
        CGS_STATIC_ASSERT((sizeof(CgsContainers::Array<BrnTraffic::VehicleRenderInfo, 64u>) == 64 * 12 + 4),
                      "the whole array is 772 bytes -- which is exactly why the console's "
                      "Construct @0x8275CF28 zeroes the live-count word at +772 and "
                      "CreateIOBuffer @0x827B7320 allocates 0x308 == 776 for a buffer whose "
                      "payload starts at +4 (WorldModule::GenerateDispatchLists' `addi r22,r19,4`)");
    }

    // X360 0x8275CF28 -- run by CreateIOBuffer<OutputBuffer_PreDispatch> @0x827B7320
    // (0x308 == 776 bytes). The entire body is two stores:
    //   stb 1, 0(this)  ;  stw 0, 0x304(this)
    void OutputBuffer_PreDispatch::Construct()
    {
        CgsModule::IOBuffer::Construct();    // stb 1, 0(this)

        maTrafficRenderInfos.Clear();        // stw 0, 0x304(this)  -- off the -1 sentinel
    }

    // X360 0x82755BB8 -- `*(this + 772) = 0` and nothing else.
    void OutputBuffer_PreDispatch::Clear()
    {
        maTrafficRenderInfos.Clear();
    }
}
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNTRAFFICENTITYMODULEIO
