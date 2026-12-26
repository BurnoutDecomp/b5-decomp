#pragma once
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include <cstring>
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"

// Canonical (DWARF) home for the crash-module IO buffers (BrnCrashModuleIO.h). MINIMAL-COMPLETE
// slice: it currently homes only BrnWorld::CrashIO::OutputBuffer_PostPhysics, scoped to the single
// X360-emitted accessor this group owns:
//   GetNetworkOutputInterface()  @ 0x827BB9C0  write-lock (bit 3) -> this + 0x10  (BrnCrashModuleIO.h:208)
//
// The crash module's other post-physics buffers (and the InputBuffer_PostPhysics read-side
// accessors, DWARF BrnCrashModuleIO.h:171) have their own owning homes / slices and are NOT
// reconstructed here.
//
// LAYOUT (X360 getter return-offset + member alignment, authoritative):
//   base  CgsModule::IOBuffer                                       (1-byte status; +1..+0xF pad)
//   +0x10 NetworkOutputInterface mNetworkOutputInterface            (16-aligned: holds an
//                                                                    EventQueue<CrashingTrafficUpdateEvent,24>
//                                                                    whose element is alignas(16))
//
// The X360 GetNetwo getter (truncated -> GetNetworkOutputInterface) asserts the buffer is locked
// for writing (status bit 3, "Not locked for writing") and returns this + 0x10. The producer
// (CrashModule::GenerateOwnedTrafficUpdates @0x827C53F0) calls this then forwards the result to
// NetworkOutputInterface::AddOwnedTrafficUpdate. The IOBuffer base is a single status byte; the
// 16-aligned mNetworkOutputInterface naturally lands at +0x10.
#include "types.hpp"
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"                          // CgsModule::IOBuffer
#include "GameShared/GameClasses/Core/CgsAssert.h"                              // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"                    // the streamed lock asserts

// ARTIST's own spelling of this header's path, as the asserts it carries record it.
#define CGS_ARTIST_BRNCRASHMODULEIO_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\crashmodule\\BrnCrashModuleIO.h"
#include "GameSource/World/CrashModule/SharedIO/BrnCrashModuleNetworkIOInterfaces.h" // NetworkOutputInterface + NetworkInputInterface
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"                     // CgsModule::VariableEventQueue<1536,16> (OutputBuffer_PostPhysics game-event queue)
#include "GameSource/World/CrashModule/SharedIO/BrnCrashModuleTrafficIOInterfaces.h" // TrafficInputInterface + TrafficOutputInterface
#include "GameSource/World/CrashModule/SharedIO/BrnCrashModuleRaceCarIOInterfaces.h" // RaceCarOutputInterface (the crash-complete ring)
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h"    // BrnPhysics::Vehicle::VehicleOutputInterface + VehicleManagerOutputInterface
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleInputInterface.h"     // BrnPhysics::Vehicle::VehicleInputInterface (OutputBuffer_PreScene +0x670)
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverInputInterface.h" // BrnPhysics::Vehicle::VehicleDriverInputInterface (InputBuffer_PreScene +0x3CD0)
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h"             // CgsSystem::TimerStatusInterface
#include "GameSource/GameState/BrnGameEvents.h"                                     // BrnGameState::GameStateModuleIO::GameEventQueue (OutputBuffer_PostPhysics)
// [crash exit 2026-08-25] InputBuffer_PreScene now holds the REAL RCEntityActiveRaceCarOutputInterface
// by value (it used to be a console-sized opaque blob), so its home header is a hard dependency.
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"

namespace BrnWorld
{
    // (RCEntityActiveRaceCarOutputInterface is now held BY VALUE by InputBuffer_PreScene, so its
//  real header is included below rather than forward-declared.)

namespace CrashIO
{
    // BrnCrashModuleIO.h:208 -- the crash module's post-physics output buffer. Console
    // allocation 3504 == status pad 16 + the 1936-byte network output interface at +0x10 + the
    // 1552-byte game-event queue at +0x7A0. The network interface widens on the host (its queue
    // carries a pointer), so only the +0x10 offset is pinned; the queue follows it by name.
    struct OutputBuffer_PostPhysics : public CgsModule::IOBuffer
    {
        // DWARF :193 `typedef GameEventQueue GameEventQueue` -- the game-state module's queue (a
        // VariableEventQueue<1536,16>, at +0x7A0); PostPhysicsUpdate posts with AddGameEvent.
        typedef BrnGameState::GameStateModuleIO::GameEventQueue GameEventQueue;

        // 0x827BB9C0 -- write-lock tripwire ("Not locked for writing"); return &mNetworkOutputInterface
        // (X360 returns this + 0x10).
        NetworkOutputInterface* GetNetworkOutputInterface();

        // :207 -- read-lock tripwire; the world's crash-to-output bridge reads the interface
        // through this one (returns +0x10).
        const NetworkOutputInterface* GetNetworkOutputInterface() const
        {
            // ARTIST 0x827A25D8: the streamed lock assert (header line 207).
            CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 207);
            return &mNetworkOutputInterface;
        }

        // ARTIST sub_827BBA68, DWARF :211: mutable queue, write-lock tripwire.
        GameEventQueue* GetGameEventQueue();

        // :210 -- read-lock tripwire; the post-physics game events (+0x7A0) the world's
        // crash-to-output bridge appends into the update output buffer.
        const GameEventQueue* GetGameEventQueue() const
        {
            // ARTIST 0x827A2680: the streamed lock assert (header line 210).
            CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 210);
            return &mGameEventQueue;
        }

        // Inlined into the buffer's CreateIOBuffer on the console: status byte, the network
        // interface's queue Construct plus its length reset, then the game-event queue Construct.
        void Construct()
        {
            CgsModule::IOBuffer::Construct();
            mNetworkOutputInterface.Construct();
            mGameEventQueue.Construct();
        }

    private:
        NetworkOutputInterface mNetworkOutputInterface;   // at offset +0x10 (16-aligned member)
        GameEventQueue         mGameEventQueue;           // console +0x7A0
    };

    // ========================================================================
    // The class:BrnWorld::CrashIO group also homes three single-accessor INPUT buffers whose
    // read-side getters the X360 emitted out-of-line. Each tests the read-lock bit
    // (`lbz r11,0(this); extrwi r11,r11,1,27` == bit 4 == IsBufferLockedForReading()) and on
    // failure fires the streamed "Not locked for reading\n" assert against BrnCrashModuleIO.h,
    // then returns the address of an embedded foreign-type member (`this + offset`). The getter
    // method names and the returned members' names are not recoverable from the truncated
    // symbols, so each returned member is modelled as correctly-positioned opaque storage so the
    // single X360-pinned return offset is exact; the preceding region (the buffer's other
    // payload, not recovered by this slice) is opaque padding.

    // BrnCrashModuleIO.h:63 (DWARF) -- crash-module pre-scene input buffer. DWARF-authoritative
    // full-member layout (the prior slice modelled this as an opaque read view with a single
    // mReadInterface @+0x3CD0, exposed as GetReadInterface; that getter is the const
    // GetVehicleDriverInterface below). Member ORDER + names from DecFIGS DWARF; every member is
    // now its real committed type (the vehicle-driver view was the last opaque blob -- G65-D1).
    // X360 member offsets (documentation): mTimerStatusInterface @+0x4, mNetworkInputInterface
    // @+0x40, mVehicleDriverInterface @+0x3CD0, mActiveRaceCarInterface @+0x5180, mGameActionQueue
    // @+0x7A70, mbPlayerPressingBoost @+0xAE80. On this PC build the embedded NetworkInputInterface
    // widens (its EventQueue holds a host pointer), so only the pointer-free prefix offset
    // (mTimerStatusInterface @+0x4) is pinned by _AssertLayout; the widening members' accessors
    // return &member (host-correct regardless of absolute offset).
    struct InputBuffer_PreScene : public CgsModule::IOBuffer
    {
        // DWARF BrnCrashModuleIO.h:47 `typedef VehicleDriverInputInterface VehicleDriverInterface;`
        // -- the driver-update records (player/AI/NETWORK/traffic) the crash module reads in
        // ResetCrashedNetworkRaceCars @0x827CE6E0. Was a 0x14B0-byte opaque blob (G65-D1).
        typedef BrnPhysics::Vehicle::VehicleDriverInputInterface VehicleDriverInterface;
        typedef CgsModule::VariableEventQueue<13312, 16> GameActionQueue;
        const GameActionQueue* GetGameActionQueue() const; // ARTIST 0x827BB528

        // ---- read-side getters (read-lock tripwire "Not locked for reading") ----
        const CgsSystem::TimerStatusInterface* GetTimerStatusInterface() const;    // 0x827BB288 -> +0x4
        const NetworkInputInterface*           GetNetworkInputInterface() const;   // 0x827BB330 -> +0x40
        const VehicleDriverInterface*          GetVehicleDriverInterface() const;  // 0x827BB3D8 -> +0x3CD0 (ex-GetReadInterface)
        // 0x827BB480 -> +0x5180. THE crash module's window onto the race cars: TickCrashes,
        // ClearupCrashes and PreSceneUpdate all reach the player index, the per-car RaceCarState
        // and the per-car flags word through this one getter.
        const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface*
            GetActiveRaceCarInterface() const;                                     // 0x827BB480 -> +0x5180
        // +0xAE80. A header inline on the console: TickCrashes folds it to a bare
        // `lbzx r11, lpInput, 0xAE80` (@0x827C66A8) with no call, and
        // BridgeInputToCrashModule writes it with a bare store (@0x827ADEF8).
        bool GetPlayerPressingBoost() const { return mbPlayerPressingBoost; }
        void SetPlayerPressingBoost(bool lbPressing) { mbPlayerPressingBoost = lbPressing; }

        // ---- write-side setters (write-lock tripwire "Not locked for writing") ----
        void SetTimerStatusInterface(const CgsSystem::TimerStatusInterface* lpInterface);   // 0x827A20A8
        void SetNetworkInputInterface(const NetworkInputInterface* lpInterface);            // 0x827ACF88
        void SetVehicleDriverInterface(const VehicleDriverInterface* lpInterface);          // 0x827A21B8
        // Latch the race-car module's pre-scene active-car view (caller
        // WorldModule::BridgeEntityModulesToCrashModule_PreScene @0x827A50D4). Pointer-only use of
        // the interface type (home: BrnRaceCarEntityModuleOutputInterface.h).
        void SetActiveRaceCarInterface(
            const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpInterface); // 0x827A2270
        // ⭐⭐ [crash exit 2026-08-25] mActiveRaceCarInterface WAS `ActiveRaceCarInterfaceStorage`
        // -- a 10480-byte OPAQUE BLOB copied in with a raw memcpy of the CONSOLE's size. That is
        // exactly the [[silent-drop-stubs]] shape and it is worse than inert: it is a WRONG-SIZE
        // copy of a host object. RCEntityActiveRaceCarOutputInterface holds pointers and
        // ResourceHandles, so its host sizeof is NOT 0x28F0; the memcpy read past (or short of)
        // the source, and every field the crash module wants -- mePlayerActiveRaceCarIndex,
        // maRaceCarStates[i], maxRaceCarFlags[i] -- sits at a HOST offset the blob cannot express.
        // The member is now the real committed type, the copy goes through the interface's own
        // operator= (already bodied in BrnRCEntityActiveRaceCarOutputInterface.cpp:105, and it is
        // what the console inlines here), and the crash module reads it BY NAME.
        void SetGameActionQueue(const GameActionQueue* lpQueue);                            // 0x827A2328

        // Construct -- no out-of-line X360 symbol: CgsIOBufferStack::CreateIOBuffer<InputBuffer_PreScene>
        // @0x827CEB30 inlines it right after Alloc(0xAE90) (0x827CEBEC..0x827CEC18). CreateIOBuffer<T>
        // calls T::Construct() statically, so until this existed the call bound to the BASE
        // CgsModule::IOBuffer::Construct and the embedded queues / interfaces were never constructed
        // (crash parity FOLLOWUPS 19). mbPlayerPressingBoost (+0xAE80) is not written by it.
        void Construct();

        static void _AssertLayout();

    private:
        CgsSystem::TimerStatusInterface mTimerStatusInterface;    // X360 +0x4    (48B POD)
        NetworkInputInterface           mNetworkInputInterface;   // X360 +0x40   (align-16; widens on host)
        VehicleDriverInterface          mVehicleDriverInterface;  // X360 +0x3CD0  (0x14B0 bytes, 16-aligned)
        BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface
                                        mActiveRaceCarInterface;  // X360 +0x5180 (widens on host)
        GameActionQueue                 mGameActionQueue;         // X360 +0x7A70
        bool                            mbPlayerPressingBoost;    // X360 +0xAE80
    };

    // BrnCrashModuleIO.h:156 (DWARF) -- crash-module post-physics input buffer. DWARF-authoritative
    // full-member layout (the prior slice modelled this as an opaque read view with a single
    // mReadInterface @+0x79B0, exposed as GetReadInterface; that getter is the const
    // GetVehicleManagerOutputInterface below). Three embedded-by-value interface members, each
    // exposed via a const read-lock getter + a write-lock setter. X360 member offsets
    // (documentation): mTrafficInputInterface @+0x8, mVehicleOutputInterface @+0xDA0,
    // mVehicleManagerOutputInterface @+0x79B0. The embedded interfaces hold host-widening
    // EventQueue members, so only the pointer-free prefix offset (mTrafficInputInterface @+0x8)
    // is pinned; the later accessors return &member (host-correct regardless of absolute offset).
    struct InputBuffer_PostPhysics : public CgsModule::IOBuffer
    {
        typedef BrnPhysics::Vehicle::VehicleOutputInterface        VehicleOutputInterface;         // DWARF :45
        typedef BrnPhysics::Vehicle::VehicleManagerOutputInterface VehicleManagerOutputInterface;  // DWARF :44

        // ---- read-side getters (read-lock tripwire "Not locked for reading") ----
        const TrafficInputInterface*         GetTrafficInputInterface() const;          // 0x827BB7C8 -> +0x8
        const VehicleOutputInterface*        GetVehicleOutputInterface() const;         // 0x827BB870 -> +0xDA0
        const VehicleManagerOutputInterface* GetVehicleManagerOutputInterface() const;  // 0x827BB918 -> +0x79B0 (ex-GetReadInterface)

        // ---- write-side setters (write-lock tripwire "Not locked for writing") ----
        void SetTrafficInputInterface(const TrafficInputInterface* lpTrafficInputInterface);                       // 0x827AD038
        void SetVehicleOutputInterface(const VehicleOutputInterface* lpVehicleOutputInterface);                    // 0x827AA388
        void SetVehicleManagerOutputInterface(const VehicleManagerOutputInterface* lpVehicleManagerOutputInterface); // 0x827AA438

        // ⭐⭐ [crash exit 2026-08-25] Construct @0x827CEA58. THIS WAS MISSING AND IT WAS FATAL THE
        // MOMENT THE MODULE WENT LIVE. CgsIOBufferStack::CreateIOBuffer<T> calls T::Construct()
        // right after placement-new; with no override here that bound to the BASE
        // CgsModule::IOBuffer::Construct, which only sets the "constructed" status bit. The
        // embedded VehicleManagerOutputInterface / VehicleOutputInterface / TrafficInputInterface
        // therefore had UNCONSTRUCTED EventQueues -- mpEvents == nullptr -- and the first frame
        // the crash bridge ran, VehicleManagerOutputInterface::operator= took its Clear()+Append()
        // path over a null mpEvents and the process took an access violation inside memcpy.
        // ⚠️ MEASURED, not theorised: the AV report named
        //   memcpy +0x131 <- VehicleManagerOutputInterface::operator= +0x397
        //                 <- WorldModule::EntityModulePostPhysicsUpdate
        // with "access violation WRITING 0x0000000000000000", preceded by the queue's own two
        // asserts ("mpEvents != NULL", CgsBaseEventQueue.h:189, and "Base event queue overflow").
        // ⭐ THE GENERAL LESSON: a buffer whose consumers are ALL gated can carry a missing
        // Construct indefinitely with nothing to notice -- the defect is created by un-gating.
        void Construct();

        static void _AssertLayout();

    private:
        TrafficInputInterface         mTrafficInputInterface;          // X360 +0x8    (DWARF :179)
        VehicleOutputInterface        mVehicleOutputInterface;         // X360 +0xDA0  (DWARF :180; align-16, widens on host)
        VehicleManagerOutputInterface mVehicleManagerOutputInterface;  // X360 +0x79B0 (DWARF :181; align-16, widens on host)
    };

    // ========================================================================
    // BrnWorld::CrashIO::OutputBuffer_PreScene (DWARF BrnCrashModuleIO.h:118). Homes the six
    // accessors the X360 emitted out-of-line for the crash module's pre-scene output buffer.
    // Three embedded interface members, each exposed via a const (read-lock) and a non-const
    // (write-lock) getter that return the SAME member address:
    //   mTrafficOutputInterface @ +0x8     read 0x827A23E0 (line 130) / write 0x827BB5D0 (line 131)
    //   mVehicleInputInterface  @ +0x670   read 0x827A2488 (line 133) / write 0x827BB678 (line 134)
    //   mRaceCarOutputInterface @ +0x231D0 read 0x827A2530 (line 136) / write 0x827BB720 (line 137)
    //
    // The const getters test the read-lock bit (`extrwi r11,r11,1,27` == bit 4) and fire
    // "Not locked for reading\n"; the non-const getters test the write-lock bit
    // (`extrwi r11,r11,1,28` == bit 3) and fire "Not locked for writing\n". Each pair returns
    // the same `this + offset` (the read/write overloads of one member accessor; the +0x231D0
    // offset is computed by the asm as `addis r3,this,2; addi r3,r3,0x31D0`).
    //
    // NAMES (PS3 DecFIGS reconcile, X360-confirmed): member + accessor names are from the PS3
    // DWARF (BrnCrashModuleIO.h:141-143 / 130-137) and corroborated by the X360 truncated
    // symbol stems (GetTr.. / GetV.. / GetRa..) plus the matching member ORDER + offsets
    // (Traffic@+0x8, Vehicle@+0x670, RaceCar@+0x231D0). All three members are the real committed
    // interface types (their homes are elsewhere; see MEMBERS below).
    // ⭐⭐ [crash exit 2026-08-25] THIS BUFFER IS ALSO THE "POST-SCENE" CRASH OUTPUT BUFFER.
    // BrnWorld::CrashModuleIO::OutputBuffer_PostScene DOES NOT EXIST. It was a phantom type
    // invented from the mangled signatures of the three post-scene crash bridges, and it stood
    // for weeks as "the single structural blocker for the whole crash-exit path".
    // PROVEN AT THE CALLER, not inferred:
    //   * WorldModule::Update @0x827D63E8 creates exactly FOUR crash IO buffers --
    //     CrashIO::{InputBuffer_PreScene, OutputBuffer_PreScene, InputBuffer_PostPhysics,
    //     OutputBuffer_PostPhysics}. There is no CreateIOBuffer<...OutputBuffer_PostScene>
    //     anywhere in the image. (Contrast TriggerEntityModuleIO::OutputBuffer_PostScene, which
    //     EntityModulePostSceneUpdate really does CreateIOBuffer/DestroyIOBuffer locally -- when
    //     the console genuinely has a distinct post-scene buffer, it makes one.)
    //   * CrashModule::PreSceneUpdate is called with `v202` (the OutputBuffer_PreScene) as its
    //     output, and EntityModulePostSceneUpdate is then called with `v202` in ARGUMENT SLOT 38
    //     -- the same local -- which is exactly the argument all three post-scene crash bridges
    //     receive. One buffer, written pre-scene, read post-scene. The crash module is a
    //     ModuleSingleBuffered: it has ONE output buffer by construction.
    //   * Consistently, the bridges call THIS type's own accessors by address:
    //     BridgeCrashModuleToRaceCarModule_PostScene @0x827AD5A0 -> 0x827A2530
    //     (GetRaceCarOutputInterface, +0x231D0); BridgeCrashModuleToTrafficModule_PostScene
    //     @0x827AD5E0 -> 0x827A23E0 (GetTrafficOutputInterface, +0x8);
    //     BridgeCrashModuleToPropModule_PostScene @0x827AAD78 -> 0x827A2530.
    // ⛔ DO NOT RE-INTRODUCE the phantom. The previous wave saw the same symbols and explained
    // them away as "two byte-identical getters that ICF folded, IDA kept one name". That theory
    // is refuted by the caller: there is no second buffer to have a second getter. Its companion
    // measurement ("CrashModuleIO::OutputBuffer_PostScene 16 bytes, racecar iface @143824 OUT OF
    // BOUNDS") was measuring the phantom's sizeof -- 143824 == 0x231D0 is precisely THIS type's
    // attested member offset, i.e. the evidence for the identity was already in the tree, read
    // as evidence against it.
    //
    // MEMBERS: real committed types in DWARF order, X360 offsets as comments and no artificial
    // padding -- the same shape InputBuffer_PostPhysics above already uses, and for the same
    // reason (these interfaces are align-16 and WIDEN on the host, so console offsets cannot be
    // reproduced and must not be static_asserted; only the ORDER is load-bearing).
    struct OutputBuffer_PreScene : public CgsModule::IOBuffer
    {
        // DWARF BrnCrashModuleIO.h:46 `typedef VehicleInputInterface VehicleInputInterface;` -- the
        // crash side's requests to the physics module (network traffic transform updates), merged
        // into the physics input by WorldModule::BridgeCrashModuleToPhysicsModule @0x827AAC70
        // (0x827AACEC `bl VehicleInputInterface::Append`). G63-D2 (crash parity 2026-09-23): this
        // was a 1-byte `VehicleInputInterfaceStorage` placeholder that Construct never touched.
        typedef BrnPhysics::Vehicle::VehicleInputInterface VehicleInputInterface;

        // +0x8 (line 130/131) -- the cleanup-traffic + network-crashing-traffic rings.
        const TrafficOutputInterface* GetTrafficOutputInterface() const;   // 0x827A23E0 read-lock
        TrafficOutputInterface*       GetTrafficOutputInterface();         // 0x827BB5D0 write-lock
        // +0x670 (line 133/134).
        const VehicleInputInterface*  GetVehicleInputInterface() const;    // 0x827A2488 read-lock
        VehicleInputInterface*        GetVehicleInputInterface();          // 0x827BB678 write-lock
        // +0x231D0 (line 136/137) -- holds the EventQueue<RaceCarCrashCompleteEvent,10> that
        // carries "this race car has finished crashing" to the race-car and prop modules.
        const RaceCarOutputInterface* GetRaceCarOutputInterface() const;   // 0x827A2530 read-lock
        RaceCarOutputInterface*       GetRaceCarOutputInterface();         // 0x827BB720 write-lock

        // ⭐ [crash exit 2026-08-25] Construct @0x827CE9E8, the twin of the InputBuffer_PostPhysics
        // one above and just as load-bearing: it is what constructs the
        // EventQueue<RaceCarCrashCompleteEvent,10> that CrashModule::ResetRaceCarFromCrashIndex
        // AddEvent()s into. Without it that AddEvent hits the queue's own "mpEvents != NULL"
        // tripwire and the crash-complete event is never posted -- i.e. the crash never ends,
        // which is the exact symptom this wave exists to remove.
        void Construct();

        static void _AssertLayout();

    private:
        TrafficOutputInterface       mTrafficOutputInterface;   // X360 +0x8     (widens on host)
        VehicleInputInterface        mVehicleInputInterface;    // X360 +0x670   (console span 0x22B60; widens on host)
        RaceCarOutputInterface       mRaceCarOutputInterface;   // X360 +0x231D0 (widens on host)
    };
}
}


namespace BrnWorld { namespace CrashIO {
    // 0x827BB288 (DWARF :75) -- read-lock tripwire; returns &mTimerStatusInterface (X360 this+0x4).
    inline const CgsSystem::TimerStatusInterface*
    InputBuffer_PreScene::GetTimerStatusInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 75);
        return &mTimerStatusInterface;
    }

    // 0x827BB330 (DWARF :78) -- read-lock tripwire; returns &mNetworkInputInterface (X360 this+0x40).
    // Truncated X360 symbol stem 'GetNetw'. Caller CrashModule::HandleNetworkCrashingTraffic.
    inline const NetworkInputInterface*
    InputBuffer_PreScene::GetNetworkInputInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 78);
        return &mNetworkInputInterface;
    }

    // 0x827BB3D8 (DWARF :81, ex-GetReadInterface) -- read-lock tripwire; returns
    // &mVehicleDriverInterface (X360 this+0x3CD0). Caller CrashModule::ResetCrashedNetworkRaceCars
    // (0x827CE788).
    inline const InputBuffer_PreScene::VehicleDriverInterface*
    InputBuffer_PreScene::GetVehicleDriverInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 81);
        return &mVehicleDriverInterface;
    }

    // 0x827BB480 (DWARF :84) -- read-lock tripwire; returns &mActiveRaceCarInterface
    // (X360 this+0x5180). Callers: CrashModule::PreSceneUpdate @0x827D3A90/@0x827D3AEC,
    // ::TickCrashes @0x827C6648/@0x827C66EC, ::ClearupCrashes.
    // [crash exit 2026-08-25] the return type is the real interface, not the ex-blob: see the
    // member's banner in BrnCrashModuleIO.h.
    inline const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface*
    InputBuffer_PreScene::GetActiveRaceCarInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 84);
        return &mActiveRaceCarInterface;
    }

    // 0x827A20A8 (DWARF :76) -- write-lock tripwire; memberwise-copy the 48-byte timer-status view
    // into mTimerStatusInterface (X360 this+0x4). The X360 inlines the two-record field-by-field
    // copy; reproduced via the authoritative CgsSystem::TimerStatusInterface::operator= (same
    // stores). Caller WorldModule::BridgeInputToCrashModule.
    inline void InputBuffer_PreScene::SetTimerStatusInterface(const CgsSystem::TimerStatusInterface* lpInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 76);
        mTimerStatusInterface = *lpInterface;
    }

    // 0x827ACF88 (DWARF :79) -- write-lock tripwire; assign the source network-input view into
    // mNetworkInputInterface (X360 this+0x40) via NetworkInputInterface::operator= (per-queue copy).
    // Caller WorldModule::BridgeInputToCrashModule.
    inline void InputBuffer_PreScene::SetNetworkInputInterface(const NetworkInputInterface* lpInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 79);
        mNetworkInputInterface = *lpInterface;
    }

    // 0x827A21B8 (DWARF :82) -- write-lock tripwire, then 0x827A2254..0x827A2260
    // `memcpy(this + 0x3CD0, lpInterface, 0x14B0)`: the whole VehicleDriverInputInterface (its
    // driver-update queue, target-assist list and base-deformation snapshot) copied in one block.
    // Reproduced as the type's own (implicit, memberwise) assignment -- the same whole-object copy,
    // sized by the host type instead of the console's 0x14B0. It stays valid for the queue's
    // address-dependent first-event offset because both ends are 16-aligned (see _AssertLayout).
    // Caller WorldModule::BridgeInputToCrashModule (0x827ADF4C).
    inline void InputBuffer_PreScene::SetVehicleDriverInterface(const VehicleDriverInterface* lpInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 82);
        mVehicleDriverInterface = *lpInterface;
    }

    // 0x827A2270 (DWARF :85) -- write-lock tripwire; blind-copy the 0x28F0-byte active-race-car view
    // into mActiveRaceCarInterface (X360 this+0x5180). DWARF ActiveRaceCarInterface ==
    // RCEntityActiveRaceCarOutputInterface (declared param type kept; the member is opaque storage).
    // Caller WorldModule::BridgeEntityModulesToCrashModule_PreScene @0x827A50D4.
    inline void InputBuffer_PreScene::SetActiveRaceCarInterface(
        const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 85);
        // [crash exit 2026-08-25] was `memcpy(&member, lpInterface, sizeof(member))` over a
        // 10480-byte console-sized blob. The member is the real type now, so the copy is the
        // interface's own operator= -- which is what the X360 inlines here (the same field-by-field
        // walk BrnRCEntityActiveRaceCarOutputInterface.cpp:105 reconstructs).
        mActiveRaceCarInterface = *lpInterface;
    }

    // 0x827A2328 (DWARF :88) -- write-lock tripwire; copy the game-action queue
    // into mGameActionQueue (X360 this+0x7A70). Caller WorldModule::BridgeInputToCrashModule.
    inline void InputBuffer_PreScene::SetGameActionQueue(const GameActionQueue* lpQueue)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 88);
        // The whole queue is assigned: VariableEventQueue declares no operator= (DWARF), and ARTIST
        // copies its 0x3410 bytes with the implicit assignment's memcpy (0x827A23C4..0x827A23D0).
        mGameActionQueue = *lpQueue;
    }

    // 0x827BB528 (DWARF :87, export name truncated) -- read-lock tripwire; returns +0x7A70.
    inline const InputBuffer_PreScene::GameActionQueue* InputBuffer_PreScene::GetGameActionQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 87);
        return &mGameActionQueue;
    }

    // 0x827BB7C8 (DWARF :168) -- read-lock tripwire; returns &mTrafficInputInterface (X360 this+0x8).
    // Truncated X360 symbol 'GetT'.
    inline const TrafficInputInterface*
    InputBuffer_PostPhysics::GetTrafficInputInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 168);
        return &mTrafficInputInterface;
    }

    // 0x827BB870 (DWARF :171) -- read-lock tripwire; returns &mVehicleOutputInterface (X360 this+0xDA0).
    // Truncated X360 symbol 'G'.
    inline const InputBuffer_PostPhysics::VehicleOutputInterface*
    InputBuffer_PostPhysics::GetVehicleOutputInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 171);
        return &mVehicleOutputInterface;
    }

    // 0x827BB918 (DWARF :174, ex-GetReadInterface) -- read-lock tripwire; returns
    // &mVehicleManagerOutputInterface (X360 this+0x79B0). Callers
    // CrashModule::ProcessCrashedRaceCarEvents / ProcessSlammedTrafficEvents / PostPhysicsUpdate.
    inline const InputBuffer_PostPhysics::VehicleManagerOutputInterface*
    InputBuffer_PostPhysics::GetVehicleManagerOutputInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 174);
        return &mVehicleManagerOutputInterface;
    }

    // 0x827AD038 (DWARF :169) -- write-lock tripwire; copies source into mTrafficInputInterface
    // (X360 this+0x8) via TrafficInputInterface::operator= (per-queue copy + bit-mask copy).
    inline void InputBuffer_PostPhysics::SetTrafficInputInterface(const TrafficInputInterface* lpTrafficInputInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 169);
        mTrafficInputInterface = *lpTrafficInputInterface;
    }

    // 0x827AA388 (DWARF :172) -- write-lock tripwire; copies source into mVehicleOutputInterface
    // (X360 this+0xDA0) via VehicleOutputInterface::operator=.
    inline void InputBuffer_PostPhysics::SetVehicleOutputInterface(const VehicleOutputInterface* lpVehicleOutputInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 172);
        mVehicleOutputInterface = *lpVehicleOutputInterface;
    }

    // 0x827AA438 (DWARF :175) -- write-lock tripwire; copies source into mVehicleManagerOutputInterface
    // (X360 this+0x79B0) via VehicleManagerOutputInterface::operator=.
    inline void InputBuffer_PostPhysics::SetVehicleManagerOutputInterface(const VehicleManagerOutputInterface* lpVehicleManagerOutputInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 175);
        mVehicleManagerOutputInterface = *lpVehicleManagerOutputInterface;
    }
}}


namespace BrnWorld { namespace CrashIO {
    // ARTIST sub_827BBA68: bit3 write-lock assertion, return member at console+0x7A0.
    inline OutputBuffer_PostPhysics::GameEventQueue* OutputBuffer_PostPhysics::GetGameEventQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 211);
        return &mGameEventQueue;
    }

    inline NetworkOutputInterface* OutputBuffer_PostPhysics::GetNetworkOutputInterface()
    {
        // The interface offset is load-bearing for this getter (the X360 returns this+0x10).
        // Pinned from inside the member so offsetof can see the private member.
        CGS_STATIC_ASSERT((offsetof(OutputBuffer_PostPhysics, mNetworkOutputInterface) == 0x10),
                      "mNetworkOutputInterface @0x10");
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n",
            CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 208);
        return &mNetworkOutputInterface;
    }
}}


namespace BrnWorld { namespace CrashIO {
    // +0x670 -- vehicle interface.
    inline const OutputBuffer_PreScene::VehicleInputInterface*
    OutputBuffer_PreScene::GetVehicleInputInterface() const   // 0x827A2488 read-lock
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 133);
        return &mVehicleInputInterface;
    }

    inline OutputBuffer_PreScene::VehicleInputInterface*
    OutputBuffer_PreScene::GetVehicleInputInterface()         // 0x827BB678 write-lock
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n",
            CGS_ARTIST_BRNCRASHMODULEIO_H_FILE, 134);
        return &mVehicleInputInterface;
    }
}}
