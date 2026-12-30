#pragma once

// ============================================================================
// BrnPhysics::Vehicle vehicle-output interfaces
//   GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h
//   (DWARF home BrnVehicleOutputInterface.h)
//
// The per-frame output payloads the vehicle manager publishes to the world/game-state modules.
// Reconstructed from BURNOUT_X360_ARTIST.XEX + the DecFIGS DWARF. Member names/types/order are
// verbatim from the DWARF; the reconstructed member offsets match the X360 accessor/operator=
// stores. These aggregates are embedded BY VALUE in the RaceCarEntityModuleIO / PhysicsModuleIO
// output buffers, so the layouts are the real full member sets (the previous NOMINAL 256-byte
// blobs are replaced).
//
// The embedded game-event queue is the recovered VariableEventQueue<1536,16>.
// ============================================================================

// CgsSceneManagerTypes.h is included here. Order from ARTIST: 0x82CD1528..0x82CD1560 in BrnPhysicsUnity2.
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerTypes.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"
#include <cstddef>     // offsetof (the traffic-state-queue seat gate inside VehicleOutputInterface)
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

#include "types.hpp"
#include "GameShared/GameClasses/Module/CgsEventQueue.h"                          // CgsModule::EventQueue<T,N>
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventLineTestNearest.h"   // InEventLineTestNearest (AddLineRequest)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"                  // CgsModule::VariableEventQueue<BUFSIZE,ALIGN>
#include "GameShared/GameClasses/Containers/CgsBitArray.h"                        // CgsContainers::BitArray<N>
#include <cstring>                                                                // std::memcpy (VehicleOutputInterface::Append's block copy)
#include "GameShared/GameClasses/Physics/CgsPhysicsSimulationIO_Events.h"         // InAddJoint / InRemoveJoint / InAddRigidBody / InRemoveRigidBody / InChangeRigidBodyInertia
#include "GameShared/GameClasses/System/Input/CgsInputTypes.h"                    // CgsInput::Device::WheelFFSpring
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"          // RaceCarState, ImpactEvent, PhysicalTrafficState + traffic/crash/reset events
#include "GameShared/GameClasses/Physics/JointId.h"   // CgsPhysics::JointId (AddJoint / RemoveJoint)
#include "GameSource/GameState/BrnGameEvents.h"                                   // BrnGameState::GameStateModuleIO::GameEventQueue (mGameEventQueue, DWARF :386)
#define CGS_ARTIST_FILE_BRNVEHICLEOUTPUTINTERFACE_H "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\vehiclemanager\\SharedIO/BrnVehicleOutputInterface.h"

namespace BrnPhysics
{
namespace Vehicle
{
    // Forward declarations, pointer-only (documented exception (b) in AGENTS.md): the publish
    // surface added below takes `const RaceCarPhysics*` / `const VehicleDriver*` and never
    // dereferences them in this header. Including RaceCarPhysics.h / BrnVehicleDriver.h here
    // would pull the whole vehicle-physics cascade into every IO buffer that embeds this
    // interface (PhysicsModuleIO, RaceCarEntityModuleIO, CrashModuleIO, ...). The real headers
    // are included by BrnVehicleOutputInterface_UpdateRaceCarState.cpp, which owns the bodies.
    class  RaceCarPhysics;   // RaceCarPhysics.h  (class)
    struct VehicleDriver;    // BrnVehicleDriver.h (struct)
    // AddTrafficState @0x825EC390 takes this by pointer and never dereferences it in the header.
    // MANGLING: the real home spells it `struct` (BrnPhysicalTrafficManager.h:369) -- keep the
    // class-key or the body will not link.
    struct PhysicalTrafficVehicle;  // BrnPhysicalTrafficManager.h (struct)

    // The per-frame aggressive-driving summary published to the GUI/scoring (5 bools).
    // DWARF BrnVehicleOutputInterface.h:283.
    struct AggressiveDrivingFlags
    {
        bool mbPlayerWonSlamThisFrame;      // +0
        bool mbPlayerLostSlamThisFrame;     // +1
        bool mbPlayerWonGrindingThisFrame;  // +2
        bool mbPlayerLostGrindingThisFrame; // +3
        bool mbRubbingThisFrame;            // +4

        // DWARF h:287 declares it in the class and the dump holds no body: ARTIST has no
        // out-of-line copy and inlines the five `stb 0` into every caller (0x825ABB88..0x825ABBA0).
        void Clear()
        {
            memset(this, 0, sizeof(*this));   // one fill: the store order at 0x82375EF0..0x82375F08
        }
    };

    // Three per-frame GUI grinding/rubbing flags. DWARF BrnVehicleOutputInterface.h:66.
    struct VehicleGuiOutputMessages
    {
        bool mbPlayerGrindingOther;  // +0
        bool mbOtherGrindingPlayer;  // +1
        bool mbRubbing;              // +2
    };

    // ------------------------------------------------------------------------
    // VehicleOutputInterface  (DWARF BrnVehicleOutputInterface.h:306)
    //   The per-race-car physics snapshot bundle: an 8-entry used-cars mask, the 8 RaceCarState
    //   snapshots, the impact/traffic-state event queues, the game-event queue and the
    //   aggressive-driving flags. sizeof matches the X360 operator= walk (mUsedRaceCars @0,
    //   maRaceCarStates @0x10, mImpactEventQueue @0x2310, mTrafficStateQueue @0x2620,
    //   mGameEventQueue @0x65F0 (0x610 bytes), mAggressiveDrivingFlags @0x6C00).
    // ------------------------------------------------------------------------
    struct CGS_ALIGN(16) VehicleOutputInterface
    {
        typedef CgsModule::EventQueue<ImpactEvent, 16>          ImpactEventQueue;           // BrnVehicleEvents.h:575
        typedef CgsModule::EventQueue<PhysicalTrafficState, 20> PhysicalTrafficStateQueue;  // BrnVehicleEvents.h:574

        // DWARF BrnVehicleOutputInterface.h:312.
        // X360-ATTESTED as the INLINED body of PhysicsModuleIO::OutputBuffer::Construct
        // @0x825ABB10 over its +44128 seat -- see the .cpp for the instruction-by-instruction
        // decode. Constructs the two event queues and the game-event queue, then zeroes the
        // used-cars bitset and the aggressive-driving flags.
        // Header-inline: the DWARF dumps hold no body for it (only calls from seven module-IO
        // constructors) and ARTIST keeps no out-of-line copy, inlining it at every site in the
        // console's own emission order (not member order): the traffic-state queue (+0x2620), the
        // impact queue (+0x2310), the game-event queue (+0x65F0), the one 8-byte zero of
        // mUsedRaceCars (`std 0`) and the five `stb 0` of the flags (+0x6C00..+0x6C04).
        void Construct()
        {
            // The native queue is embedded directly; its full extent is attested here.
            CGS_STATIC_ASSERT((sizeof(CgsModule::VariableEventQueue<1536, 16>) == 0x610),
                          "GameEventQueue native extent");

            mTrafficStateQueue.Construct();       // +0x2620
            mImpactEventQueue.Construct();        // +0x2310
            GetGameEventQueue()->Construct();     // +0x65F0
            mUsedRaceCars.UnSetAll();             // +0      (the single `std 0`)
            mAggressiveDrivingFlags.Clear();      // +0x6C00 (the five `stb 0`)
        }

        // No out-of-line console copy: its one caller,
        // PostWorldInputBuffer::Construct, inlines it right after the active race-car interface's
        // Clear, as the two queue-length stores (+0x2628 traffic-state, +0x2318 impact), the
        // game-event queue's Clear (+0x65F0), the 8-byte zero over the used-cars bits and the five
        // flag bytes, in that order.
        void Clear()
        {
            mTrafficStateQueue.Clear();
            mImpactEventQueue.Clear();
            GetGameEventQueue()->Clear();
            mUsedRaceCars.UnSetAll();
            mAggressiveDrivingFlags.Clear();
        }

        // Header-inline (DWARF BrnVehicleOutputInterface.h:61 declares it, no .cpp definition; ARTIST has no
        // out-of-line copy and inlines it into every caller: PostSimulationInputBuffer::AppendVehicleOutputInterface
        // and WorldModule::BridgePhysicsToOutput 0x827AEB44..0x827AEB7C). Appends the source's
        // traffic-state (+0x2620), impact (+0x2310) and game-event (+0x65F0) queues onto this interface's,
        // then copies the used-cars bitset (`ld / std`, +0) and the eight race-car states in one block
        // (0x2300 bytes at +0x10: ARTIST 0x827AEB7C calls the CRT memcpy 0x82C0A630 there, not XMemCpy, so it is
        // `std::memcpy` and not CgsCore::MemCpy, which forwards to XMemCpy). The queue lengths are not reset first
        // and the aggressive-driving flags are not copied.
        void Append(const VehicleOutputInterface* lpOther)
        {
            mTrafficStateQueue.Append(lpOther->mTrafficStateQueue);
            mImpactEventQueue.Append(lpOther->mImpactEventQueue);
            GetGameEventQueue()->Append(*lpOther->GetGameEventQueue());

            mUsedRaceCars = lpOther->mUsedRaceCars;

            std::memcpy(maRaceCarStates, lpOther->maRaceCarStates, sizeof(maRaceCarStates));
        }

        // @0x825EC390 (285) -- BODIED wave T3 (physical traffic) in this group's .cpp. Retyped
        // from the old `const void*` to the DWARF's second parameter (BrnVehicleOutputInterface.h
        // :352, `void AddTrafficState(EntityId, const PhysicalTrafficVehicle*)`); the caller
        // PhysicalTrafficManager::WriteOutVehicleStats @0x825F0308 passes &mpaTrafficVehicles[i].
        void AddTrafficState(CgsSceneManager::EntityId lEntityID, const PhysicalTrafficVehicle* lpPhysicalTrafficVehicle);

        // DWARF :354. The read half of the pair above. No out-of-line X360 symbol: the console
        // inlines it as a bare `<vehicleOut> + 0x2620` at its one consumer,
        // TrafficEntityModule::HandleExternalResponses @0x82732C68 (0x2620 == 9760 ==
        // mTrafficStateQueue's seat below), then walks it with GetLength()/GetEvent.
        const PhysicalTrafficStateQueue* GetTrafficStateQueue() const { return &mTrafficStateQueue; }

        const RaceCarState* GetRaceCarState(s32 liRaceCarIndex) const;  // DWARF h:343, @0x822B4860
        RaceCarState*       GetRaceCarState(s32 liRaceCarIndex);         // DWARF h:347, @0x825C08D0

        const CgsContainers::BitArray<8u>& GetUsedCarsBitArray() const { return mUsedRaceCars; } // DWARF :370

        // THE PUBLISH SURFACE.
        // Four DWARF-declared methods (BrnVehicleOutputInterface.h :323 / :328 / :333 / :339),
        // all four X360-ATTESTED by VehicleManager::WriteOutVehicleStats @0x8263F460, which is
        // the console's only caller of the first and inlines the other three:
        //     UpdateRaceCarState  -> out-of-line @0x825EC808 (535 insns), `bl` at 0x8263F724
        //     SetEntityID         -> inlined,  `stw r11, 0x3D8(state)` == maRaceCarStates[i].mEntityId
        //     SetRaceCarHidden    -> inlined,  `stb r11, 0x462(state)` == ....mbIsHidden
        //     SetWheelTransform   -> inlined,  the 4x4 `lvx128/stvx128` run at 0x8263F7F4..0x8263F844
        // Bodied in BrnVehicleOutputInterface_UpdateRaceCarState.cpp.
        //
        // THE INDEX ARGUMENT IS THE ENTITY INDEX, NOT THE RACE-CAR SLOT, on UpdateRaceCarState
        // ALONE -- and that is the console's own arithmetic, reproduced rather than "corrected":
        // WriteOutVehicleStats passes `maRaceCarEntityIDs[liRaceCar].GetEntityIndex()`
        // (`lwzx r11,r31,r18 ; extrwi r4,r11,14,8` == (id >> 10) & 0x3FFF) while every OTHER
        // store in the same iteration is indexed by liRaceCar. The two coincide on the console
        // because the vehicle manager mints each race car's EntityId with entityIndex == its own
        // slot; if they ever diverge on this build the divergence is the create path's, not this
        // function's. FLAGGED for the verifier.
        void UpdateRaceCarState(s32 liRaceCarIndex,
                                const RaceCarPhysics* lpRaceCarPhysics,
                                const VehicleDriver*  lpDriver,
                                bool                  lbForceReset);
        void SetEntityID(s32 liRaceCarIndex, CgsSceneManager::EntityId lEntityID);
        void SetRaceCarHidden(s32 liRaceCarIndex, bool lbHidden);
        void SetWheelTransform(u8 lu8RaceCarIndex, u8 lu8Wheel, Matrix44Affine lTransform);

        // ADDITIVE GROW, flagged. The DWARF names only the CONST bitset accessor (:370); this is
        // its non-const sibling, and it exists because WriteOutVehicleStats' very first act is a
        // whole-word write of the vehicle manager's live-car bitset over this member --
        //     addis r9,r18,1 ; addi r9,r9,-0x5340   ; == &VehicleManager::mUsedRaceCars (this+44224)
        //     ld    r10,0(r9)  ;  std r10,0(r19)    ; == lpOutputInterface->mUsedRaceCars = ...
        // -- which the console emits inline (member access from a friend/same-TU context that this
        // reconstruction cannot reproduce). Exposing the member's own accessor pair is the smallest
        // honest seam; no field is reordered or retyped.
        CgsContainers::BitArray<8u>& GetUsedCarsBitArray() { return mUsedRaceCars; }

        // ADDITIVE GROW, flagged -- the same smallest-honest-seam pattern as GetUsedCarsBitArray
        // above: VehicleManager::ApplyShunt/ApplySlam @0x8261A5F4/@0x8261A79C reach this queue by
        // raw offset (`lwz r11,8(r31) ; addi r4,r11,0x2310`) from what is friend/same-TU context
        // on the console. No field reordered or retyped.
        ImpactEventQueue* GetImpactEventQueue() { return &mImpactEventQueue; }

        // The read twin. NetworkAggressiveDrivingManager reads the impacts through the
        // read-locked post-simulation buffer.
        const ImpactEventQueue* GetImpactEventQueue() const { return &mImpactEventQueue; }

        // @0x823C89C8 operator= is IMPLICIT: DWARF BrnVehicleOutputInterface.h:283 declares no copy
        // assignment, so ARTIST's body is the compiler's member-wise one (mUsedRaceCars word copy, the
        // RaceCarState array through RaceCarState::operator=, each EventQueue member's own operator=,
        // the game-event queue block copy, the flags array).

        // The game-event queue @0x65F0 as its
        // DWARF :386; X360 addresses this queue directly at +0x65F0.
        BrnGameState::GameStateModuleIO::GameEventQueue* GetGameEventQueue() { return &mGameEventQueue; }
        const BrnGameState::GameStateModuleIO::GameEventQueue* GetGameEventQueue() const { return &mGameEventQueue; }

        // MOVED HERE 2026-08-24 (physics mount wave B3b) from VehicleManagerOutputInterface,
        // where task #110 proved it was minted on the wrong class: the two driver-feedback
        // bytes the takedown-scored path writes are THIS interface's mAggressiveDrivingFlags
        // @0x6C00. Parameter meaning is asm-true (HandleRaceCarRaceCarContact
        // @0x82643B00..0x82643B20: won |= playerWon via `or r9,r9,r27`; lost |= !playerWon via
        // the cntlzw/extrwi of the same flag). Bodied in BrnVehicleOutputInterface.cpp.
        void FlagTakedownScoredForDriver(bool lbPlayerWon);

        // ADDITIVE 2026-09-03 (crash-state wave): mutable access to the five per-frame flags for
        // VehicleManager::UpdateAggressiveDriving @0x82640690, which the console emits as direct
        // byte stores at +0x6C02/+0x6C03/+0x6C04 (mbPlayerWonGrindingThisFrame /
        // mbPlayerLostGrindingThisFrame / mbRubbingThisFrame) -- same-TU member access on console.
        AggressiveDrivingFlags* GetAggressiveDrivingFlags() { return &mAggressiveDrivingFlags; }
        // DWARF BrnVehicleOutputInterface.h:109 -- the const overload (a pointer there). Read by
        // RaceCarEntityModule::CopyAggressiveDrivingDataFromPhysics through the post-physics input buffer's const accessor.
        const AggressiveDrivingFlags* GetAggressiveDrivingFlags() const { return &mAggressiveDrivingFlags; }

    private:
        CgsContainers::BitArray<8u> mUsedRaceCars;            // @0x0000  (DWARF :382)
        RaceCarState                maRaceCarStates[8];       // @0x0010  (DWARF :383, stride 1120)
        ImpactEventQueue            mImpactEventQueue;        // @0x2310  (DWARF :384)
        PhysicalTrafficStateQueue   mTrafficStateQueue;       // @0x2620  (DWARF :385)
        // DWARF :386 types it GameEventQueue (a VariableEventQueue<1536,16> with the typed AddGameEvent; 0x610 ==
        // 1552 bytes, no members of its own).
        BrnGameState::GameStateModuleIO::GameEventQueue mGameEventQueue; // @0x65F0 (DWARF :386)
        AggressiveDrivingFlags      mAggressiveDrivingFlags;  // @0x6C00  (DWARF :387)

        // mTrafficStateQueue is private, so offsetof on it needs the complete-class context a
        // member function body provides (same idiom as BrnPlayerDriverControls::_AssertLayout).
        // Never called. It pins the one seat callers reach by name instead of by byte: the
        // world -> sound bridge and TrafficEntityModule::HandleExternalResponses both land on
        // this member, and both are only correct while it sits here.
        static void _AssertTrafficStateQueueSeat()
        {
            CGS_STATIC_ASSERT((offsetof(VehicleOutputInterface, mTrafficStateQueue) == 0x2620),
                          "VehicleOutputInterface::mTrafficStateQueue @+0x2620");
        }
    };

    // ------------------------------------------------------------------------
    // CrashingRaceCarInterface  (DWARF BrnVehicleOutputInterface.h:399)
    //   An 8-entry scratch array of "is this race car crashing" flags, populated from a
    //   VehicleOutputInterface by SetFromVehicleOutputInterface.
    // ------------------------------------------------------------------------
    struct CrashingRaceCarInterface
    {
        void Clear();
        // Copy each in-use car's RaceCarState::mbCrashing flag (element +0x44A) into the array. Header-inline in
        // DWARF (locals liRaceCarIndex :922, lpRaceCarState :928); ARTIST 0x823625C0 is the out-of-line copy the
        // GameState unity emitted. For every race-car slot in use (mUsedRaceCars bit set); the per-iteration
        // index<8 guard is the inlined CgsBitArray bounds assert (loop-bounded, never fires).
        void SetFromVehicleOutputInterface(const VehicleOutputInterface* lpVehicleOutputInterface)
        {
            for (s32 liRaceCarIndex = 0; liRaceCarIndex < 8; ++liRaceCarIndex)
            {
                if (lpVehicleOutputInterface->GetUsedCarsBitArray().IsBitSet(static_cast<u32>(liRaceCarIndex)))
                {
                    const RaceCarState* lpRaceCarState = lpVehicleOutputInterface->GetRaceCarState(liRaceCarIndex);
                    mabCrashingRaceCars[liRaceCarIndex] = lpRaceCarState->mbCrashing;
                }
            }
        }
        // Inline on the console: a bare byte load at every use, no assert (PaybackManager
        // 0x82397848 `lbzx r11, r3, r11` off the interface copy). It had no body anywhere, which
        // parked every PaybackManager arm that polls it (crash parity FX-GS follow-up, 2026-09-23).
        bool IsCrashing(s32 liIndex) const { return mabCrashingRaceCars[liIndex]; }

    private:
        bool mabCrashingRaceCars[8];   // @0
    };

    // ------------------------------------------------------------------------
    // VehicleManagerOutputInterface  (DWARF BrnVehicleOutputInterface.h:82)
    //   The vehicle-manager's traffic/race-car event-queue bundle plus the traffic-type request
    //   queue, GUI messages and the wheel FFB spring. The full member set is laid out (all element
    //   types are committed); mCrashedTrafficEventQueue is the first member at offset 0.
    // ------------------------------------------------------------------------
    struct CGS_ALIGN(16) VehicleManagerOutputInterface
    {
        // ---- ADDITIVE (moved 2026-07-24 from the retired BrnVehicleManager.h shell;
        //      declare-only surface, bodied by this interface's own TU) ----
        //
        // TWO OF THE THREE BELOW ARE ON THE WRONG CLASS -- PROVEN 2026-08-03 (task #110),
        // NOT FIXED HERE. They are not X360 symbols at all (nothing named GetEventQueue,
        // AddRemappedEntityIdEvent or FlagTakedownScoredForDriver exists in progress/identity.json);
        // they are accessor names a previous wave minted over raw offsets on the sink pointer the
        // asm calls r17, and it attached them to THIS class. The asm settles which object r17 is:
        //     0x826437A4  addi r3, r17, 0x65F0   ; bl VariableEventQueue<1536,16>::AddEventSafe
        //     0x82643B48  addi r3, r17, 0x65F0   ; bl VariableEventQueue<1536,16>::AddEvent
        //     0x82643B00  lbz  r9, 0x6C00(r17)
        //     0x82643B1C  stb  r9, 0x6C00(r17)
        // 0x65F0 == 26096 and 0x6C00 == 27648 are, EXACTLY, VehicleOutputInterface::
        // mGameEventQueue and VehicleOutputInterface::mAggressiveDrivingFlags -- see that
        // struct's member table thirty lines above. VehicleManagerOutputInterface's own last member
        // ends at 0x87C, so +26096 and +27648 are ~24 KB OUT OF BOUNDS for the class they are
        // declared on; a body written here could only have reached them by leaving the object.
        // The load-bearing consequence is at the CALL SITES: BrnVehicleManager.cpp:611/707/738
        // invoke these on `lpManagerOutputInterface`, but r17 is the *other* interface argument.
        // ⇒ Before bodying any of these, move the two out-of-bounds ones onto the VehicleOutputInterface
        // the contact handler is actually handed (mind that BrnGameState::GameStateModuleIO has its
        // own same-named class -- decide which of the two r17 is) and re-point the call sites.
        // AddRemappedEntityIdEvent is the one that DOES belong here: its +1872 == 0x750 is
        // mTrafficTypeRequestQueue, in bounds and on this class.

        // RETIRED 2026-08-24 (physics mount wave B3b): `GetEventQueue()` -- the WRONG-CLASS
        // accessor the block above proved (0x65F0 is VehicleOutputInterface's game-event queue)
        // -- is deleted; the monolith call sites now go through the sink they were always aimed
        // at, VehicleOutputInterface::GetGameEventQueue().

        // The cross-module "a race car crashed" event. Declare-only -- bodied by the interface's
        // own TU.
        // SURFACE COMPLETED 2026-09-11 (the SetRaceCarCrashing wave). The five-argument modelled
        // surface this used to carry dropped four of the event's own fields on the floor, and two
        // of them were load-bearing: the crasher id and the takedown type. The body hard-coded
        // them to 0 and E_TAKEDOWN_NONE, and the takedown detector drops any crash event whose
        // type is NONE -- so no car-vs-car crash committed by the physics sink could ever be
        // scored as a takedown. Every argument below now maps one-to-one onto a RaceCarCrashEvent
        // field, so nothing is modelled away any more.
        // DWARF BrnVehicleOutputInterface.h:115, X360 0x825E6F60: the victim is the 64-bit VolumeInstanceId (r4), the
        // speed (f32) takes r6's slot, then the four bools, then the takedown type; it returns the new slot
        // (miLength - 1).
        s32 AddRaceCarCrashEvent(VolumeInstanceId lRaceCarID,
                                 CgsSceneManager::EntityId lCrasherID,
                                 Vector3 lCollisionNormal,
                                 Vector3 lContactPoint,
                                 f32 lfSpeedMPH,
                                 bool lbIsPrimaryCrash,
                                 bool lbRemoveHandlingVolumeFromScene,
                                 bool lbCarIsAI,
                                 bool lbCarIsNetwork,
                                 BrnGameState::ETakedownType leInstantTakedownType);

        // sink+1872: the secondary "remapped entity id" sub-event the type-2-id path fires. Declare-only.
        // IN BOUNDS AND ON THE RIGHT CLASS: 1872 == 0x750 == mTrafficTypeRequestQueue below.
        void AddRemappedEntityIdEvent(u32 luRemappedActiveRaceCarIndex);

        // RETIRED 2026-08-24 (physics mount wave B3b): `FlagTakedownScoredForDriver(bool)` --
        // the other WRONG-CLASS accessor -- moved onto VehicleOutputInterface (whose
        // mAggressiveDrivingFlags @0x6C00 the asm actually writes), with the asm-true parameter
        // meaning (lbPlayerWon: won |= x, lost |= !x per @0x82643B00..0x82643B20).


        typedef CgsModule::EventQueue<TrafficCrashedEvent, 20> TrafficCrashedEventQueue;      // :55
        typedef CgsModule::EventQueue<TrafficSlammedEvent, 20> TrafficSlammedEventQueue;      // :56
        typedef CgsModule::EventQueue<TrafficCrashedEvent, 10> FineTrafficCrashedEventQueue;  // :57
        typedef CgsModule::EventQueue<RaceCarCrashEvent, 8>    RaceCarCrashEventQueue;        // :58
        typedef CgsModule::EventQueue<RaceCarResetEvent, 8>    RaceCarResetEventQueue;        // :59
        typedef CgsModule::EventQueue<CreateVehicleResult, 8>  CreateVehicleResultQueue;      // :54
        typedef CgsModule::EventQueue<u16, 32>                 TrafficTypeRequestQueue;       // BrnTrafficTypeInterface.h:50
        typedef CgsModule::EventQueue<TrafficRemovedEvent, 25> RemovedTrafficEventQueue;      // :60

        // DWARF BrnVehicleOutputInterface.h:86, and an
        // OUT-OF-LINE X360 symbol at 0x822E6790 (25 instructions) -- not an inline, so the body
        // in the .cpp is a direct transcription rather than an inference. Called by
        // PhysicsModuleIO::OutputBuffer::Construct @0x825ABB10 over its +41952 seat.
        void Construct();

        // @0x825C0658: queue a "physical-traffic vehicle crashed" event and return its slot index.
        s32 AddCrashedTrafficEvent(VolumeInstanceId lVolumeInstanceID, CgsSceneManager::EntityId lCrasherEntityID);

        // @0x825C0758 (25 insns) -- a REAL out-of-line body,
        // not an inline: it was simply missing from .ida-exports and was dumped with headless idat
        // for this wave. DWARF BrnVehicleOutputInterface.h:217 `int32_t AddTrafficRemovedEvent(
        // EntityId, ETrafficType)`. Three asserts (this header's own :481/:482/:484), then append
        // to mRemovedTrafficEventQueue (console +0x7A0) and return miLength - 1.
        // Callers: PhysicalTrafficManager::RecycleTrafficVehicle x2, ::CheckForTrafficHittingWater.
        s32 AddTrafficRemovedEvent(CgsSceneManager::EntityId lRemovedVehicleEntityId, ETrafficType leTrafficType);

        // @0x827A9B20 operator= is IMPLICIT: DWARF BrnVehicleOutputInterface.h:130 declares no copy
        // assignment, so ARTIST's body is the compiler's member-wise one (each EventQueue member's own
        // operator= clears the queue and Appends the source's events, the two small PODs copy by value).
        // Called by *::InputBuffer_PostPhysics::SetVehicleManagerOutputInterface and
        // WorldModule::BridgePhysicsToOutput.

        // DWARF-attested accessor
        // (BrnVehicleOutputInterface.h:256 `void SetPlayerWheelFFSpring(const CgsInput::
        // Device::WheelFFSpring&)`); the X360 inlines it as the two-word copy into +0x874
        // (UpdateVehiclePhysics @0x82645FB8..C4).
        void SetPlayerWheelFFSpring(const CgsInput::Device::WheelFFSpring& lrSpring)
        {
            mWheelFFSpring = lrSpring;
        }
        // DWARF BrnVehicleOutputInterface.h:173; ARTIST InputPostWorld reaches the same
        // member through UpdateOutputBuffer::GetVehicleManagerOutputInterface and copies it.
        const CgsInput::Device::WheelFFSpring& GetPlayerWheelFFSpring() const
        {
            return mWheelFFSpring;
        }

        // DWARF-attested (BrnVehicleOutputInterface.h:214
        // `int32_t AddCreateVehicleResult(CreateVehicleResult)`), and the X360 inlines it as a bare
        // `addi r11, <managerOut>, 0x6C0` + `bl BaseEventQueue<CreateVehicleResult>::AddEvent` at
        // the tail of VehicleManager::ProcessCreateEvents (@0x82616818 / @0x826173E4). 0x6C0 ==
        // 1728 == mCreateVehicleResultQueue's seat below, so the accessor is the same member the
        // console addresses, reached by name instead of by that offset.
        // The DWARF returns int32_t (the slot index -- the queue length after the append, minus
        // one, the same convention as AddCrashedTrafficEvent). ProcessCreateEvents ignores it.
        s32 AddCreateVehicleResult(CreateVehicleResult lResult)
        {
            mCreateVehicleResultQueue.AddEvent(lResult);
            return mCreateVehicleResultQueue.GetLength() - 1;
        }

        // The READ half of the pair
        // above. DWARF-attested (BrnVehicleOutputInterface.h:148, dumpfile :232
        // `const VehicleManagerOutputInterface::CreateVehicleResultQueue* GetCreateVehicleResults()
        // const`), and X360-attested at its one consumer: RaceCarEntityModule::
        // ProcessCreateVehicleEvents @0x822FF620 reaches the queue with a bare
        // `addi r30, r3, 0x6C0` (0x822FF6A0) off the VehicleManagerOutputInterface it just
        // fetched, then walks it with `lwz r11, 8(r30)` (miLength) + BaseEventQueue<
        // CreateVehicleResult>::GetEvent -- i.e. the accessor is inlined there, over exactly
        // mCreateVehicleResultQueue's own seat (0x6C0 == 1728, the member below).
        // Same shape as the sibling GetXxxQueue readers the DWARF lists at :142/:145/:151/:154.
        const CreateVehicleResultQueue* GetCreateVehicleResults() const
        {
            return &mCreateVehicleResultQueue;
        }

        // [teleport] ADDED 2026-08-21 (gateui r9, the reset-drain wave). Same shape and the
        // same derivation as AddCreateVehicleResult above: the console inlines it as a bare
        // `<managerOut> + 0x5B0` handed to BaseEventQueue<RaceCarResetEvent>::AddEvent at the
        // tail of VehicleManager::ProcessResetEvents (@0x82617E1C loads the pre-computed
        // pointer into r3, @0x82617E28 `bl BrnPhysics__Vehicle__RaceCarResetEvent___AddEvent`).
        // 0x5B0 == 1456 == mRaceCarResetEventQueue's seat below, so this is the same member the
        // console addresses, reached by name instead of by that offset.
        // The queue is the WORLD side's notification that a car was re-placed; nothing on this
        // build drains it yet (RaceCarEntityModule::ProcessResetOnTrackResultQueue is not
        // reconstructed), so posting into it is inert-but-faithful.
        // DWARF BrnVehicleOutputInterface.h: void AddRaceCarResetEvent(EActiveRaceCarIndex, bool, Vector3); ARTIST expands it in
        // ProcessResetEvents (0x82617E10..0x82617E28).
        void AddRaceCarResetEvent(EActiveRaceCarIndex leActiveRaceCarIndex, bool lbResettingAfterWreck, Vector3 lResetPosition)
        {
            RaceCarResetEvent lEvent;
            lEvent.meActiveRaceCarIndex  = leActiveRaceCarIndex;
            lEvent.mbResettingAfterWreck = lbResettingAfterWreck;
            lEvent.mResetPosition        = lResetPosition;
            mRaceCarResetEventQueue.AddEvent(lEvent);
        }

        // ADDED wave T3 (physical traffic): the three DWARF-declared read accessors
        // (BrnVehicleOutputInterface.h :223 / :226 / :229) this interface's only world-side
        // consumer needs. All three are HEADER INLINES on the console -- no out-of-line symbol
        // exists -- and TrafficEntityModule::HandleExternalResponses @0x82732C68 folds each as a
        // bare displacement off the interface it just fetched: +0 (mCrashedTrafficEventQueue),
        // +336 == 0x150 (mSlammedTrafficEventQueue), +928 == 0x3A0 (mRaceCarCrashEventQueue).
        // Those three displacements are exactly the member seats below. No layout, member or
        // existing signature is touched.
        const TrafficCrashedEventQueue* GetCrashedTrafficEventQueue() const { return &mCrashedTrafficEventQueue; }
        const TrafficSlammedEventQueue* GetSlammedTrafficEventQueue() const { return &mSlammedTrafficEventQueue; }
        const RaceCarCrashEventQueue*   GetRaceCarCrashEventQueue()   const { return &mRaceCarCrashEventQueue; }
        // DWARF BrnVehicleOutputInterface.h:229; TrafficEntityModule::HandleResetRaceCarEvents
        // @0x82742CE8 inlines it as `addi r27, <managerOut>, 0x5B0` (0x82742D30) == the seat below.
        const RaceCarResetEventQueue*   GetRaceCarResetEventQueue()   const { return &mRaceCarResetEventQueue; }

        // ADDITIVE 2026-09-06 (traffic-demotion wave), same family and same evidence as the
        // three above: TrafficEntityModule::PostPhysicsUpdate @0x8274E880 folds this accessor
        // to a bare `addi r4, <managerOut>, 0x7A0` before calling HandleRecycledTraffic
        // @0x82741780, and 0x7A0 == 1952 is exactly mRemovedTrafficEventQueue's seat below.
        // No layout, member or existing signature is touched.
        const RemovedTrafficEventQueue* GetRemovedTrafficEventQueue() const { return &mRemovedTrafficEventQueue; }

        // DWARF-attested
        // (BrnVehicleOutputInterface.h:205 `void AddSlammedTrafficEvent(EntityId, EntityId,
        // eCrashTrafficType, float32_t, float32_t)`) and X360-attested at its two call sites:
        // PhysicalTrafficManager::SetTrafficVehicleChecked @0x8262D9F8 and ::SetTrafficVehicleSlammed
        // @0x825F00C0 both fold it to a bare `addi r3, <managerOut>, 0x150` handed to
        // BaseEventQueue<TrafficSlammedEvent>::AddEvent over a 5-word stack record. 0x150 == 336 ==
        // mSlammedTrafficEventQueue's seat below, so this reaches the same member by name. The five
        // parameters ARE the five TrafficSlammedEvent fields, in order.
        void AddSlammedTrafficEvent(CgsSceneManager::EntityId lTrafficId, CgsSceneManager::EntityId lEntityThatSlammedIt,
                                    eCrashTrafficType leCrashTrafficType,
                                    f32 lfSteeringDirection, f32 lfDriveDirection)
        {
            TrafficSlammedEvent lEvent;
            lEvent.mTrafficId           = lTrafficId;
            lEvent.mEntityThatSlammedIt = lEntityThatSlammedIt;
            lEvent.meCrashTrafficType   = leCrashTrafficType;
            lEvent.mfSteeringDirection  = lfSteeringDirection;
            lEvent.mfDriveDirection     = lfDriveDirection;
            mSlammedTrafficEventQueue.AddEvent(lEvent);
        }

        // ADDITIVE 2026-09-03 (crash-state wave): mutable access to the three GUI grinding/rubbing
        // bytes for VehicleManager::UpdateAggressiveDriving @0x82640690, which the console emits
        // as direct byte stores at +0x79C/+0x79D/+0x79E (mbPlayerGrindingOther /
        // mbOtherGrindingPlayer / mbRubbing).
        VehicleGuiOutputMessages* GetVehicleGuiOutputMessages() { return &mVehicleGuiOutputMessages; }

        // ADDITIVE 2026-09-09 (gate wave, lane 03), same family and same evidence as the
        // Get*EventQueue accessors above: PhysicalTrafficManager::
        // PassNearbyCrashingTrafficIdsToRaceCarModule folds this to a bare displacement of 752
        // off the manager-output interface it is handed, and 752 == 0x2F0 is exactly
        // mFineTrafficCrashedEventQueue's seat below. Its consumer,
        // BrnWorld::RaceCarEntityModule::UpdateNearMisses, folds the same 752 off its own input
        // buffer. Mutable because the producer appends to it. No layout, member or existing
        // signature is touched.
        FineTrafficCrashedEventQueue& GetFineTrafficCrashedEventQueue()
        {
            return mFineTrafficCrashedEventQueue;
        }

        // The read side of the same seam (2026-09-11): the consumer reaches this interface
        // through InputBuffer_PostPhysics::GetVehicleManagerOutputInterface, which hands back a
        // const pointer, so it needs the const overload to drain the queue.
        const FineTrafficCrashedEventQueue& GetFineTrafficCrashedEventQueue() const
        {
            return mFineTrafficCrashedEventQueue;
        }

        // ⭐ [traffic-type wave 2026-09-14] The READ half of the +0x750 pair, DWARF
        // BrnVehicleOutputInterface.h:235 (`const VehicleManagerOutputInterface::
        // TrafficTypeRequestQueue* GetTrafficTypeRequestQueue() const`). It has no out-of-line
        // X360 symbol because the one console consumer INLINES it: TrafficEntityModule::
        // PostPhysicsUpdate @0x8274EEBC emits `addi r4, r30, 0x750` on the pointer
        // InputBuffer_PostPhysics::GetVehicleManagerOutputInterface @0x82711700 just returned,
        // and hands that to ProcessTrafficTypeRequests. 1872 == 0x750 is provenance for WHICH
        // member; the body below is by name.
        const TrafficTypeRequestQueue* GetTrafficTypeRequestQueue() const
        {
            return &mTrafficTypeRequestQueue;
        }

        // The WRITE half of the +0x750 pair (crash-parity FX-SHOWTIME2, 2026-09-24). Also inlined
        // by its one console user, PhysicsModule::HandleGameActions @0x825A72F0 case 116:
        // `bl 0x8259FFD8 ; addi r3, r3, 0x750 ; bl 0x825A3148` (@0x825A7848..0x825A7854) -- the
        // write-locked output buffer's interface, + this member, EventQueue<u16,32>::AddEvent.
        TrafficTypeRequestQueue* GetTrafficTypeRequestQueue()
        {
            return &mTrafficTypeRequestQueue;
        }

    private:
        TrafficCrashedEventQueue     mCrashedTrafficEventQueue;     // @0x0000  (DWARF :176)
        TrafficSlammedEventQueue     mSlammedTrafficEventQueue;     // @0x0150  (DWARF :177)
        FineTrafficCrashedEventQueue mFineTrafficCrashedEventQueue; // @0x02F0  (DWARF :178)
        RaceCarCrashEventQueue       mRaceCarCrashEventQueue;       // @0x03A0  (DWARF :179)
        RaceCarResetEventQueue       mRaceCarResetEventQueue;       // @0x05B0  (DWARF :180)
        CreateVehicleResultQueue     mCreateVehicleResultQueue;     // @0x06C0  (DWARF :181)
        TrafficTypeRequestQueue      mTrafficTypeRequestQueue;      // @0x0750  (DWARF :182)
        VehicleGuiOutputMessages     mVehicleGuiOutputMessages;     // @0x079C  (DWARF :183)
        RemovedTrafficEventQueue     mRemovedTrafficEventQueue;     // @0x07A0  (DWARF :184)
        CgsInput::Device::WheelFFSpring mWheelFFSpring;             // @0x0874  (DWARF :185)
    };

    // ------------------------------------------------------------------------
    // VehicleOutputRequestInterface  (DWARF BrnVehicleOutputInterface.h:197)   NEW 2026-08-03
    //
    // The vehicle manager's REQUEST channel into the physics simulation: six queues of
    // "please do this to the simulation" events, drained by
    // PhysicsModule::BridgeVehicleManagerRequestsToSimulation.
    //
    // THE LAYOUT IS DERIVED, NOT GUESSED, AND IT CLOSES ON TWO INDEPENDENT ASM PINS.
    // The member ORDER is the DecFIGS DWARF's (BrnVehicleOutputInterface.h:263,264,265,268,270,271).
    // Two absolute member offsets are pinned by the X360 asm:
    //   * mAddJointQueue    @ 39904 -- VehicleOutputRequestInterface::AddJoint @0x825E7170 ends
    //       `addis r3,r28,1 ; addi r3,r3,-0x6420 ; bl BaseEventQueue<InAddJoint>::AddEvent`
    //       (65536 - 0x6420 == 39904).  [that function is an .ida-exports HOLE -- absent from
    //        identity.json AND from the PS3 set; pulled with headless IDA 9.3, 53 instructions]
    //   * mRemoveJointQueue @ 41840 -- ArticulatedJointPool::SendCreateRemoveJointEvents @0x826013C0
    //       does `addis r26,r26,1 ; addi r26,r26,-0x5C90` before
    //       `bl BaseEventQueue<InRemoveJoint>::AddEvent` (65536 - 0x5C90 == 41840).
    // Running the chain forward from 0 using ONLY element strides that were attested elsewhere
    // (each of the five payload types carries its own X360 stride derivation in
    // CgsPhysicsSimulationIO_Events.h; VariableEventQueue<N,16> is 1 + N -> 4-aligned + 12):
    //     mRequiredRigidBodiesQueue     16 + 50*192 =  9616      [    0 ..  9616)
    //     mRemoveRigidBodyQueue         16 + 50*16  =   816      [ 9616 .. 10432)
    //     mRequestFineLineQueue                       13456      [10432 .. 23888)
    //     mChangeRigidBodyInertiaQueue  16 + 200*80 = 16016      [23888 .. 39904)   <-- PIN 1 hit
    //     mAddJointQueue                16 + 10*192 =  1936      [39904 .. 41840)   <-- PIN 2 hit
    //     mRemoveJointQueue             16 + 10*8   =    96      [41840 .. 41936)
    // Both pins land with ZERO slack, so sizeof == 41936 -- and the HOST reproduces it exactly,
    // because every element type is pointer-free and BaseEventQueue<T>'s only pointer sits inside a
    // header that is padded to 16 on both targets (X360 4+4+4 -> 16-aligned element array; host
    // 8+4+4 == 16). The gate is in ArticulatedJointPool_layout_check.cpp.
    //
    // FLAG (named honestly rather than hidden): the DWARF spells mRequestFineLineQueue's type
    // `CgsSceneManager::SceneManagerIO::InFineQueryQueue<13440>`, which the DWARF also shows is
    // `: public VariableEventQueue<13440,16>` WITH NO DATA MEMBERS OF ITS OWN (only the four
    // LineTest*/VolumeTest* helpers). That derived class has no home in this tree yet, so the
    // member is declared as its base. Layout-identical; the four helpers are simply not reachable
    // through this member until the SceneManagerIO fine-query TU lands.
    //
    // FLAG: only the two joint methods are declared. The DWARF lists twelve more (Append, Construct,
    // Clear, CreateNewRigidBody, RemoveRigidBody, AddLineRequest, AddChangeRigidBodyInertiaEvent and
    // the five Get*Queue accessors); none of them is bodied anywhere in this tree, and per the
    // "gate each DWARF declaration on X360 attestation" rule they are left out rather than declared
    // as an unbacked surface.
    // ------------------------------------------------------------------------
    struct CGS_ALIGN(16) VehicleOutputRequestInterface
    {
        typedef CgsPhysics::PhysicsSimulationIO::InAddJoint    InAddJoint;     // BrnVehicleQueues.h:39 element
        typedef CgsPhysics::PhysicsSimulationIO::InRemoveJoint InRemoveJoint;  // BrnVehicleQueues.h:41 element

        typedef CgsModule::EventQueue<CgsPhysics::PhysicsSimulationIO::InAddRigidBody, 50>            InAddRigidBodyQueue;           // BrnVehicleQueues.h:32
        typedef CgsModule::EventQueue<CgsPhysics::PhysicsSimulationIO::InRemoveRigidBody, 50>         InRemoveRigidBodyQueue;        // BrnVehicleQueues.h:33
        typedef CgsModule::VariableEventQueue<13440, 16>                                              OutFineQueryQueue;             // BrnPhysicsToSceneQueueIO.h:41 (see FLAG above)
        typedef CgsModule::EventQueue<CgsPhysics::PhysicsSimulationIO::InChangeRigidBodyInertia, 200> InChangeRigidBodyInertiaQueue; // InputBuffer::InChangeRigidBodyInertiaQueue
        typedef CgsModule::EventQueue<InAddJoint, 10>                                                 AddArticulatedJointQueue;      // BrnVehicleQueues.h:39
        typedef CgsModule::EventQueue<InRemoveJoint, 10>                                              RemoveArticulatedJointQueue;   // BrnVehicleQueues.h:41

        // DWARF :204 / :201, both now X360-ATTESTED
        // by PhysicsModule::Update @0x825B0640, which inlines BOTH bodies:
        //   * Construct: CreateIOBuffer<VehicleManagerOutputBuffer> @0x8259DAF0 constructs
        //     the buffer's embedded interface (PS3 keeps VehicleManagerOutputBuffer::
        //     Construct out of line, which lands here). The PC stack template reaches this the
        //     same way -- CreateIOBuffer<T> runs T::Construct (2026-08-15).
        //   * Append: Update's tail drains the vehicle-manager request buffer into the
        //     module output buffer's request interface with exactly five queue appends
        //     (0x825B2480..0x825B24C0): InAddRigidBody<50>::Append @0x825A3898 (+0),
        //     InRemoveRigidBody<50>::Append @0x825A3988 (+9616), VariableEventQueue
        //     <13440,16>::Append<13440,16> @0x825AC068 (+10432), InAddJoint<10>::Append
        //     @0x825A3A68 (+39904), InRemoveJoint<10>::Append @0x825A3B58 (+41840).
        // mChangeRigidBodyInertiaQueue (+23888) is NOT appended here -- that queue
        //     is drained separately by BridgeVehicleManagerToSimulation_PostPhysics
        //     @0x825ADF60 into the SIM input buffer. Reproduced as-is.
        // Append is bodied in BrnVehicleOutputInterface.cpp.
        //
        // Construct is header-inline: ARTIST keeps no out-of-line copy of it (the universe has no
        // function of the name) and inlines it into PhysicsModuleIO::OutputBuffer::Construct
        // 0x825ABB8C..0x825ABBDC, which constructs the six queues in this order (the fine-line queue
        // second: 0x825ABBA8 +0x28C0, then the remove-rigid-body queue +0x2590).
        void Construct()
        {
            mRequiredRigidBodiesQueue.Construct();
            mRequestFineLineQueue.Construct();
            mRemoveRigidBodyQueue.Construct();
            mChangeRigidBodyInertiaQueue.Construct();
            mAddJointQueue.Construct();
            mRemoveJointQueue.Construct();
        }
        // DWARF :201. ARTIST has no copy: PhysicsModule::Update expands the five appends (0x825B2470..0x825B24C0). The inertia queue is
        // left out.
        void Append(const VehicleOutputRequestInterface* lpOtherInterface)
        {
            mRequiredRigidBodiesQueue.Append(lpOtherInterface->mRequiredRigidBodiesQueue);   // 0x825A3898
            mRemoveRigidBodyQueue.Append(lpOtherInterface->mRemoveRigidBodyQueue);           // 0x825A3988
            mRequestFineLineQueue.Append(lpOtherInterface->mRequestFineLineQueue);           // 0x825AC068
            mAddJointQueue.Append(lpOtherInterface->mAddJointQueue);                         // 0x825A3A68
            mRemoveJointQueue.Append(lpOtherInterface->mRemoveJointQueue);                   // 0x825A3B58
        }

        // DWARF :207. ARTIST has no out-of-line copy: VehicleManagerOutputBuffer::Destruct inlines it
        // (0x825ED06C..0x825ED0AC): the first queue's length store, the fine-line queue's out-of-line Clear,
        // then the four remaining length stores (+0x2598, +0x5D58, +0x9BE8, +0xA378 from the buffer's +0x10).
        void Clear()
        {
            mRequiredRigidBodiesQueue.Clear();
            mRequestFineLineQueue.Clear();
            mRemoveRigidBodyQueue.Clear();
            mAddJointQueue.Clear();
            mChangeRigidBodyInertiaQueue.Clear();
            mRemoveJointQueue.Clear();
        }

        // DWARF :225, header-inline: VehicleManager::GenerateAboveGroundLineTests 0x82633A78..0x82633AEC builds the event on the stack
        // and posts it as type 6.
        void AddLineRequest(CgsSceneManager::SceneQueryId lQueryId, u32 lx32EntityTypeFlags, u8 lxVolumeTypeFlags,
                            Vector3 lLineStart, Vector3 lLineEnd, CgsSceneManager::EntityId lExcludeEntityId)
        {
            CgsSceneManager::SceneManagerIO::InEventLineTestNearest lEvent;
            lEvent.mQueryId = lQueryId;
            lEvent.mx32EntityTypeFlags = lx32EntityTypeFlags;
            lEvent.mxVolumeTypeFlags = lxVolumeTypeFlags;
            lEvent.mLineStart = lLineStart;
            lEvent.mLineEnd = lLineEnd;
            lEvent.mExcludeEntityId = lExcludeEntityId;
            lEvent.meExclusionMode = CgsSceneManager::SceneManagerIO::E_EXCLUDE_ENTITY_ONLY;
            mRequestFineLineQueue.AddEvent<CgsSceneManager::SceneManagerIO::InEventLineTestNearest>(lEvent, 6);
        }

        // DWARF :216 `int32_t RemoveRigidBody(RigidBodyId, bool)`, header-inline (PS3 lines :676 / :677): ARTIST builds the event on
        // the stack and posts it, e.g. VehicleManager::ProcessRemoveEvents 0x826164D0..0x826164E8.
        s32 RemoveRigidBody(CgsPhysics::RigidBodyId lRigidBodyId, bool lbFailIfRigidBodyNotFound)
        {
            CgsPhysics::PhysicsSimulationIO::InRemoveRigidBody lEvent;
            lEvent.mID = lRigidBodyId;
            lEvent.mbFailIfRigidBodyNotFound = lbFailIfRigidBodyNotFound;
            mRemoveRigidBodyQueue.AddEvent(lEvent);
            return mRemoveRigidBodyQueue.GetLength() - 1;
        }

        // @0x825E7170 (DWARF :236). Validate the event's three handles, then queue it.
        // Bodied in BrnVehicleOutputInterface.cpp -- out of line, exactly as the console emits it.
        void AddJoint(const InAddJoint& lAddJointEvent);

        // DWARF :241. The console has NO out-of-line symbol for this one: it is inlined into
        // ArticulatedJointPool::SendCreateRemoveJointEvents @0x826013C0, whose asm carries the
        // assert (SharedIO/BrnVehicleOutputInterface.h:730) and then the queue AddEvent at +41840.
        // Header-inline here, matching that.
        void RemoveJoint(const InRemoveJoint& lRemoveJointEvent)
        {
            CGS_ASSERT_AT(!lRemoveJointEvent.mu64Id.IsInvalid(),
                       "!lRemoveJointEvent.mId.IsInvalid()", CGS_ARTIST_FILE_BRNVEHICLEOUTPUTINTERFACE_H, 730);
            mRemoveJointQueue.AddEvent(lRemoveJointEvent);
        }

        // the two joint-queue read accessors
        // (DWARF :256 / :259). Now X360-ATTESTED, which is what had gated them out: the drain
        // PhysicsModule::BridgeVehicleManagerRequestsToSimulation @0x825AB968 names
        // GetAddJointQueue in its own assert string ("lpRequestInterface->GetAddJointQueue()->
        // GetLength() == 0", reading the miLength word at +0x9BE8 == mAddJointQueue+8) and then
        // feeds `this + 0xA370` == &mRemoveJointQueue to AppendRemoveJointQueue<10>. Both were
        // header-inline on the console (no out-of-line emissions); header-inline here.
        const AddArticulatedJointQueue*    GetAddJointQueue()    const { return &mAddJointQueue; }
        const RemoveArticulatedJointQueue* GetRemoveJointQueue() const { return &mRemoveJointQueue; }

        // three more of the DWARF's five Get*Queue
        // accessors, now X360-ATTESTED by BridgeVehicleManagerToSimulation_PostPhysics
        // @0x825ADF60, which reads exactly these three seats (+9616 / +0 / +23888) off the
        // request interface and feeds them to the sim Append*Queue drains.
        // ADDITIVE 2026-08-26 (resetpump wave): the FOURTH of the DWARF's five Get*Queue
        // accessors, now X360-ATTESTED. VehicleManager::GenerateAboveGroundLineTests @0x82633990
        // forms `addi r15, r4, 0x28C0` on this very interface and then calls
        // VariableEventQueue<13440,16>::AddEvent<InEventLineTestNearest> on it -- i.e. the
        // console inlined this accessor at that call site, and +0x28C0 is mRequestFineLineQueue.
        OutFineQueryQueue*             GetRequestFineLineQueue()        { return &mRequestFineLineQueue; }
        // DWARF BrnVehicleOutputInterface.h:578 `const VehicleOutputRequestInterface::OutFineQueryQueue *
        // GetLineTestRequests() const;` (header-inline). WorldModule::BridgePhysicsSceneQueriesToScene
        // @0x827A8D20 holds the physics OUTPUT buffer const (read-locked getter @0x8279F448) and forms
        // `addi r27, r3, 0x28C0` on the interface it returns, then walks the queue with
        // GetFirstEvent/GetNextEvent (both const).
        const OutFineQueryQueue*       GetLineTestRequests() const      { return &mRequestFineLineQueue; }

        // DWARF BrnVehicleOutputInterface.h:572 / :575 / :581: the read side; PhysicsModule's PostScene / PostPhysics bridges read them
        // through the read-locked buffer (0x825AB45C.., 0x825ADFB4..).
        const InAddRigidBodyQueue*           GetRequiredRigidBodies()         const { return &mRequiredRigidBodiesQueue; }
        const InRemoveRigidBodyQueue*        GetRemovedRigidBodies()          const { return &mRemoveRigidBodyQueue; }
        const InChangeRigidBodyInertiaQueue* GetChangeRigidBodyInertiaQueue() const { return &mChangeRigidBodyInertiaQueue; }

        InRemoveRigidBodyQueue*        GetRemoveRigidBodyQueue()        { return &mRemoveRigidBodyQueue; }
        InAddRigidBodyQueue*           GetRequiredRigidBodiesQueue()    { return &mRequiredRigidBodiesQueue; }
        // DWARF, by value: VehicleManager::ProcessCreateEvents copies the 192-byte event before AddEvent (0x826171B0).
        s32 CreateNewRigidBody(CgsPhysics::PhysicsSimulationIO::InAddRigidBody lEvent)
        {
            mRequiredRigidBodiesQueue.AddEvent(lEvent);
            return mRequiredRigidBodiesQueue.GetLength() - 1;
        }
        InChangeRigidBodyInertiaQueue* GetChangeRigidBodyInertiaQueue() { return &mChangeRigidBodyInertiaQueue; }

        // Never called; bodied in BrnVehicleOutputInterface.cpp (a MOUNTED TU) and nothing but
        // static_asserts. Static so it can see the private queue block through offsetof.
        static void _AssertLayout();


    private:
        InAddRigidBodyQueue           mRequiredRigidBodiesQueue;     // @0x0000  (DWARF :263)
        InRemoveRigidBodyQueue        mRemoveRigidBodyQueue;         // @0x2590  (DWARF :264)
        OutFineQueryQueue             mRequestFineLineQueue;         // @0x28C0  (DWARF :265)
        InChangeRigidBodyInertiaQueue mChangeRigidBodyInertiaQueue;  // @0x5D50  (DWARF :268)
        AddArticulatedJointQueue      mAddJointQueue;                // @0x9BE0  (DWARF :270) ASM-PINNED
        RemoveArticulatedJointQueue   mRemoveJointQueue;             // @0xA370  (DWARF :271) ASM-PINNED
    };
}
}

#undef CGS_ARTIST_FILE_BRNVEHICLEOUTPUTINTERFACE_H

#ifndef CGS_ARTIST_BRNVEHICLEOUTPUTINTERFACE_H_FILE
#define CGS_ARTIST_BRNVEHICLEOUTPUTINTERFACE_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\vehiclemanager\\SharedIO/BrnVehicleOutputInterface.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnPhysics { namespace Vehicle {
    // @0x825C0658  VehicleManagerOutputInterface::AddCrashedTrafficEvent
    //   Queue a "physical-traffic vehicle crashed" event and return its slot index. The
    //   VolumeInstanceId's embedded entity word (high 32 bits) is the crashing vehicle's own entity
    //   id; lCrasherEntityID is the "other" party. If they are equal the vehicle crashed into
    //   itself -- a diagnostic-only dev-assert (non-gating: the event is queued either way). The
    //   event is always appended to the FIRST member, mCrashedTrafficEventQueue (offset 0), and the
    //   freshly-added slot index (miLength - 1) is returned.
    //
    inline s32 VehicleManagerOutputInterface::AddCrashedTrafficEvent(VolumeInstanceId lVolumeInstanceID,
                                                              CgsSceneManager::EntityId         lCrasherEntityID)
    {
        TrafficCrashedEvent lEvent;                                                             // :443
        CGS_ASSERT_STREAM_AT(static_cast<u32>(lVolumeInstanceID.muId >> 32) != static_cast<u32>(lCrasherEntityID),
                             "Traffic entity " << CgsDev::E_PRINTMODE_HEX << lVolumeInstanceID.muId
                                 << " crashed into itself. Other=" << static_cast<u32>(lCrasherEntityID),
                             CGS_ARTIST_BRNVEHICLEOUTPUTINTERFACE_H_FILE, 445);

        lEvent.mTrafficVolumeInstanceID = lVolumeInstanceID;
        lEvent.mCrasherEntityID         = lCrasherEntityID;
        mCrashedTrafficEventQueue.AddEvent(lEvent);

        // return miLength - 1 (index of the just-added event).
        return mCrashedTrafficEventQueue.GetLength() - 1;
    }

    // @0x825C0758 (25 insns) VehicleManagerOutputInterface::AddTrafficRemovedEvent
    // This function was ABSENT from
    //   .ida-exports/BURNOUT_X360_ARTIST.XEX (no per-function JSON); the body below is a direct
    //   transcription of a headless-idat dump taken for this wave, not an inference. DWARF
    //   BrnVehicleOutputInterface.h:217.
    //
    //   Three asserts in order, then one append. The queue seat is the console's +0x7A0 == 1952
    //   (`addi r3, r29, 0x7A0` @0x825C08B4), reached BY NAME here; the length/max reads at +0x7A8
    //   and +0x7A4 are the same member's miLength/miMaxLength.
    // The FIRST assert is the console's own capacity tripwire and it is NOT gating -- the
    //   append happens either way, exactly as shipped (25 slots, one frame).
    inline s32 VehicleManagerOutputInterface::AddTrafficRemovedEvent(CgsSceneManager::EntityId     lRemovedVehicleEntityId,
                                                              ETrafficType leTrafficType)
    {
        CGS_ASSERT_STREAM_AT(mRemovedTrafficEventQueue.GetLength() < mRemovedTrafficEventQueue.GetMaxLength(),
                             "Trying to recycle more than " << mRemovedTrafficEventQueue.GetMaxLength()
                                 << " traffic vehicles in a single frame",
                             CGS_ARTIST_BRNVEHICLEOUTPUTINTERFACE_H_FILE, 481);
        CGS_ASSERT_STREAM_AT(lRemovedVehicleEntityId.GetOwner() == KU_ENTITYTYPE_TRAFFIC_VEHICLE,
                             "Trying to remove non-traffic vehicle in AddTrafficRemovedEvent()",
                             CGS_ARTIST_BRNVEHICLEOUTPUTINTERFACE_H_FILE, 482);
        CGS_ASSERT_AT(leTrafficType < E_TRAFFIC_TYPE_COUNT, "leTrafficType < E_TRAFFIC_TYPE_COUNT", CGS_ARTIST_BRNVEHICLEOUTPUTINTERFACE_H_FILE, 484); // :484

        TrafficRemovedEvent lEvent;
        lEvent.mRemovedVehicleEntityId = lRemovedVehicleEntityId;
        lEvent.meTrafficType           = leTrafficType;
        mRemovedTrafficEventQueue.AddEvent(lEvent);

        return mRemovedTrafficEventQueue.GetLength() - 1;
    }

inline s32 VehicleManagerOutputInterface::AddRaceCarCrashEvent(VolumeInstanceId lRaceCarID,
                                                        CgsSceneManager::EntityId lCrasherID,
                                                        Vector3 lCollisionNormal,
                                                        Vector3 lContactPoint,
                                                        f32 lfSpeedMPH,
                                                        bool lbIsPrimaryCrash,
                                                        bool lbRemoveHandlingVolumeFromScene,
                                                        bool lbCarIsAI,
                                                        bool lbCarIsNetwork,
                                                        BrnGameState::ETakedownType leInstantTakedownType)
{
    RaceCarCrashEvent lEvent;                                                                  // :511
    EActiveRaceCarIndex leActiveRaceCarIndex =
        static_cast<EActiveRaceCarIndex>(lRaceCarID.GetEntityIDEntityIndex());                // :512
    CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                         "Invalid race car index in AddRaceCarCrashEvent, volume inst. ID = " << CgsDev::E_PRINTMODE_HEXONCE << lRaceCarID.muId << ", race car index = " << leActiveRaceCarIndex,
                         CGS_ARTIST_BRNVEHICLEOUTPUTINTERFACE_H_FILE, 516);                                                // :516
    CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                         "Invalid race car index in AddRaceCarCrashEvent, volume inst. ID = " << CgsDev::E_PRINTMODE_HEXONCE << lRaceCarID.muId << ", race car index = " << leActiveRaceCarIndex,
                         CGS_ARTIST_BRNVEHICLEOUTPUTINTERFACE_H_FILE, 517);                                                // :517

    lEvent.mRaceCarVolumeInstanceID      = lRaceCarID;
    lEvent.mCrasherEntityID              = lCrasherID;
    lEvent.mCollisionNormal              = lCollisionNormal;
    lEvent.mContactPoint                 = lContactPoint;
    lEvent.mfSpeedMPH                    = lfSpeedMPH;
    lEvent.mbIsPrimaryCrash              = lbIsPrimaryCrash;
    lEvent.mbRemoveHandlingVolumeFromScene = lbRemoveHandlingVolumeFromScene;
    lEvent.mbCarIsNetwork                = lbCarIsNetwork;
    lEvent.mbCarIsAI                     = lbCarIsAI;
    lEvent.meInstantTakedownType         = leInstantTakedownType;

    mRaceCarCrashEventQueue.AddEvent(lEvent);

    // return miLength - 1 (the just-added slot), as AddCrashedTrafficEvent does.
    return mRaceCarCrashEventQueue.GetLength() - 1;
}
}}

#ifndef CGS_ARTIST_BRNVEHICLEOUTPUTINTERFACE_H_FILE2
#define CGS_ARTIST_BRNVEHICLEOUTPUTINTERFACE_H_FILE2 "..\\..\\..\\GameSource\\Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnPhysics { namespace Vehicle {
    // @0x822B4860  VehicleOutputInterface::GetRaceCarState (const, DWARF h:343; IDA truncates the
    //   name to "GetRaceCar"). Its callers hold a const interface (CrashingRaceCarInterface::
    //   SetFromVehicleOutputInterface 0x823625C0, DWARF const VehicleOutputInterface*).
    inline const RaceCarState* VehicleOutputInterface::GetRaceCarState(s32 liRaceCarIndex) const
    {
        CGS_ASSERT_AT(mUsedRaceCars.IsBitSet(static_cast<u32>(liRaceCarIndex)),
                      "mUsedRaceCars.IsBitSet( liRaceCarIndex )", CGS_ARTIST_BRNVEHICLEOUTPUTINTERFACE_H_FILE2, 834);
        return &maRaceCarStates[liRaceCarIndex];
    }

    // @0x825C08D0  VehicleOutputInterface::GetRaceCarState (non-const, DWARF h:347): called by the
    //   writers VehicleManager::UpdateFatalCrashFlags / WriteOutVehicleStats.
    inline RaceCarState* VehicleOutputInterface::GetRaceCarState(s32 liRaceCarIndex)
    {
        CGS_ASSERT_AT(mUsedRaceCars.IsBitSet(static_cast<u32>(liRaceCarIndex)),
                      "mUsedRaceCars.IsBitSet( liRaceCarIndex )", CGS_ARTIST_BRNVEHICLEOUTPUTINTERFACE_H_FILE, 842);
        return &maRaceCarStates[liRaceCarIndex];
    }

    inline void VehicleOutputRequestInterface::AddJoint(const InAddJoint& lAddJointEvent)
    {
        CGS_ASSERT_AT(!lAddJointEvent.mu64Id.IsInvalid(),
                   "!lAddJointEvent.mId.IsInvalid()", CGS_ARTIST_BRNVEHICLEOUTPUTINTERFACE_H_FILE, 718);
        // X360 qword_82F2A3A8 == CgsPhysics::K_INVALID_RIGID_BODY_ID (CgsRigidBody.h:41, ~0ull);
        // the RigidBodyId -> u64 conversion is the class's own `operator u64() const` (:35), which
        // is what the console's bare `ld`/`cmpld` pair is.
        CGS_ASSERT_AT(lAddJointEvent.mu64ParentBodyId != CgsPhysics::K_INVALID_RIGID_BODY_ID,
                   "lAddJointEvent.mParentBodyId != CgsPhysics::K_INVALID_RIGID_BODY_ID", CGS_ARTIST_BRNVEHICLEOUTPUTINTERFACE_H_FILE, 719);
        CGS_ASSERT_AT(lAddJointEvent.mu64ChildBodyId != CgsPhysics::K_INVALID_RIGID_BODY_ID,
                   "lAddJointEvent.mChildBodyId != CgsPhysics::K_INVALID_RIGID_BODY_ID", CGS_ARTIST_BRNVEHICLEOUTPUTINTERFACE_H_FILE, 720);

        mAddJointQueue.AddEvent(lAddJointEvent);
    }
}}
