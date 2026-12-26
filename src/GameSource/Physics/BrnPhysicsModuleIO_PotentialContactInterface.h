// ============================================================================
// b5-decomp/src/GameSource/Physics/BrnPhysicsModuleIO_PotentialContactInterface.h
//
// BrnPhysics::PhysicsModuleIO::PotentialContactInterface -- the physics module's
// potential-contact IO sub-interface. Reconstructed from BURNOUT_X360_ARTIST.XEX
// (Construct 0x825A96C8, SetConstQueue 0x825A03C8, GetLength 0x825A0498,
// AddEvent 0x825E72F0, GetEvent 0x825A0578) with member NAMES/TYPES/ORDER from the
// DecFIGS DWARF (references/DecFIGS/dwarfdump/GameSource/Physics/BrnPhysicsModuleIO.h,
// struct @:24; members mpQueue :30 (:246), maCustomEventQueues :37 (:247)).
//
// LAYOUT (DWARF member order + X360 store offsets):
//   base   CgsModule::IOBuffer                     (1-byte status @+0)
//   +4      const InPotentialContactQueue* mpQueue                          :246
//   +16     CustomPotentialContactQueue    maCustomEventQueues[14]          :247
//
// Offset proof (X360, 32-bit): Construct sets the constructed flag at +0 and nulls mpQueue
// at +4 (stw 0,4(r3)); the first custom queue's base is at +16 (addi r31,r3,0x20 = maEvents;
// queue base = maEvents-0x10 = +16), each EventQueue<T,2048> having stride 0x28010
// (=163856 = 16-byte queue header + 2048*80). GetLength reads maCustomEventQueues[0].miLength
// at this+0x18 (queue0 base +16, miLength +8) and mpQueue->miLength at mpQueue+8. NB: no
// offsetof pins are emitted -- mpQueue is a raw pointer that widens to 8 bytes on the 64-bit
// host, so the X360 32-bit member offsets are not reproducible/assertable here.
//
// InPotentialContactQueue == OutputBuffer::OutPotentialContactQueue ==
// EventQueue<CgsSceneManager::SceneManagerIO::PotentialContact,2048> (DWARF
// BrnPhysicsModuleIO.h:26/:34). Both the const source queue and the 14 custom queues are that
// same fixed-capacity type; the element is the already-committed 80-byte
// CgsSceneManager::SceneManagerIO::PotentialContact (SharedIO/CgsPotentialContact.h). Only
// the five X360-emitted methods of this batch are bodied; the ~30 Get*Queue accessors
// (DWARF :162-241) are declared additively as they land.
//
// NOTE (latent, pre-existing): a DIFFERENT, incompatible minimal definition of this same
// fully-qualified class is homed in
// GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPartPool.h
// (nested CustomPotentialContactQueue = {mpContacts, mu32Pad, miNumContacts}, accessors
// GetHingedBodyPartWithWorldQueue/GetHingedBodyPartWithCarQueue over
// BrnPhysics::Deformation::PotentialContact). No TU includes BOTH headers today, so the build
// is clean; but they cannot coexist in one TU. Rehoming BodyPartPool onto this authoritative
// type is deferred (out of scope for landing this IO family) -- see the wave5 report FLAG.
// ============================================================================
#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"

#include "GameShared/GameClasses/Module/CgsIOBuffer.h"                        // CgsModule::IOBuffer
#include "GameShared/GameClasses/Module/CgsEventQueue.h"                      // CgsModule::EventQueue
#include "GameShared/GameClasses/SceneManager/SharedIO/CgsPotentialContact.h" // CgsSceneManager::SceneManagerIO::PotentialContact
#include "GameShared/GameClasses/Development/CgsStrStream.h"                  // CGS_ASSERT_STREAM_AT
#include "GameShared/GameClasses/Core/CgsAssert.h"                            // CGS_ASSERT_AT (AddEvent(u32))
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                    // gpDebugPrint / gxMessageFilterFlags (AddEvent(u32))
#include "GameSource/Physics/ContactSpies/BrnContactId.h"                     // BrnPhysics::ContactId (GetEvent(ContactId) key)

namespace BrnPhysics
{
namespace PhysicsModuleIO
{
    struct PotentialContactInterface : public CgsModule::IOBuffer
    {
        // DWARF BrnPhysicsModuleIO.h:34 / :26.
        typedef CgsModule::EventQueue<CgsSceneManager::SceneManagerIO::PotentialContact, 2048> CustomPotentialContactQueue;
        // DWARF names this OutputBuffer::OutPotentialContactQueue; it is the same fixed-cap
        // EventQueue<PotentialContact,2048> instantiation (that TU is not in this slice, so it
        // is aliased to CustomPotentialContactQueue here -- identical underlying type).
        typedef CustomPotentialContactQueue                                                    InPotentialContactQueue;

        static const s32 KI_CUSTOM_QUEUE_COUNT = 14;   // Construct loop count (r30 = 0xE)

        // ---- X360-emitted methods bodied in this slice --------------------------------
        void Construct();                                          // @0x825A96C8  :41 (:134)
        void SetConstQueue(const InPotentialContactQueue* lpQueue); // @0x825A03C8 :44 (:138) write-lock
        void AddEvent(const CgsSceneManager::SceneManagerIO::PotentialContact& lEvent); // @0x825E72F0 :47 (:142) write-lock

        // DWARF :51 (:147, body hint :601): the
        // CUSTOM-QUEUE AddEvent overload -- inline in the console header (assert
        // BrnPhysicsModuleIO.h:596), which is why the X360 also emits an out-of-line local copy
        // (sub_825E73D0) that AddContactResultsToQueue / EndPartContactGeneration /
        // AddArticulatedJointContacts call. Assert the queue id against E_NUM_CUSTOM_QUEUE_TYPES,
        // warn on a full queue ("PHYSICS WARNING: Run out of space in contact queue N"), then the
        // bounds-gated AddEventSafe into maCustomEventQueues[luQueueID]. NO lock tripwire -- the
        // console body carries none (it runs under the caller's write lock).
        void AddEvent(u32 luQueueID, const CgsSceneManager::SceneManagerIO::PotentialContact& lrEvent); // @0x825E73D0 :51 (:147)
        s32  GetLength() const;                                    // @0x825A0498  :59 (:150) read-lock
        const CgsSceneManager::SceneManagerIO::PotentialContact& GetEvent(s32 liIndex) const; // @0x825A0578 :62 (:154) read-lock

        // DWARF :65 (:159): the ContactId-keyed
        // accessor @0x825A06A0 -- resolve a contact spy's muTag back to its potential-contact
        // record. Queue id 0 (E_QUEUE_TYPE_EXTERNAL_FROM_SCENE_CONTACTS) routes through
        // GetEvent(s32) (the mpQueue/custom split); any other id indexes maCustomEventQueues
        // [queue id] directly with its own bounds tripwire (BrnPhysicsModuleIO.h:674). Called by
        // PhysicsModule::ProcessContactSpy @0x825AB5A4. Bodied in the sibling .cpp.
        const CgsSceneManager::SceneManagerIO::PotentialContact& GetEvent(ContactId lContactId) const; // @0x825A06A0 :65 (:159)

        // Read access to the custom sub-queue the race-car-vs-world crash-prediction pass consumes.
        // The X360 crash-prediction driver (VehicleManager::HandleCrashPredictionForRaceCarAndWorld
        // @0x82640C28) reaches this queue via an inlined `this + 983152`, which is
        // maCustomEventQueues[6] (983152 == 16-byte base + 6 * 0x28010 stride). ADDITIVE inline
        // accessor -- byte offset (index 6) is asm-proven.
        // NAME PROVEN 2026-08-14 (walls leg 3): the old "FLAGGED as unproven" caveat retires --
        // DoRaceCarWorldContactValidation @0x825EB6C8 asserts
        // "lpPotentialContactInterface->GetRaceCarWithWorldQueueValidated()->GetLength() == 0"
        // (BrnVehicleManagerContactGeneration.cpp:1384) against EXACTLY this+983152, binding the
        // DWARF accessor name to index 6 by the console's own assert string.
        const CustomPotentialContactQueue& GetRaceCarWithWorldQueueValidated() const { return maCustomEventQueues[6]; }

        // the RAW (unvalidated) race-car-vs-world queue,
        // maCustomEventQueues[5]. Index binding asm-proven twice over: the harvest posts race-car
        // world contacts with UserTagA == 5 (DoRaceCarWorldContactGeneration's baked `li 5` queue
        // selector -> AddContactResultsToQueue -> AddEvent(5, ...)), and
        // DoRaceCarWorldContactValidation drains `this + 819296` == 16 + 5*0x28010 before
        // appending survivors to [6] "Validated". NAME is the DWARF accessor
        // (BrnPhysicsModuleIO.h dwarfdump :80 GetRaceCarWithWorldQueue) -- the [5]-raw / [6]-
        // validated pairing is exactly the raw/Validated name split.
        const CustomPotentialContactQueue& GetRaceCarWithWorldQueue() const { return maCustomEventQueues[5]; }

        // DeformationManager::AddArticulatedJointContacts
        // @0x825DB190 (PS3 0x739FAC names the drain verbatim) walks `maCustomEventQueues[12]` --
        // the articulated-joint (traffic cab/trailer) contact queue; both entity ids are asserted
        // TRAFFIC_VEHICLE owners at :1033/:1034. Same additive-inline pattern as [5]/[6] above.
        const CustomPotentialContactQueue& GetArticulatedJointQueue() const { return maCustomEventQueues[12]; }

        // The two hinged-body-part queues the pool's
        // UpdateJoinedParts drains.
        //
        // INDEX CORRECTED 2026-08-23 (traffic wave 4, fix B) -- THEY WERE [7]/[8], WHICH
        // COLLIDED HEAD-ON WITH GetRaceCarWithRaceCarQueue/GetRaceCarWithTrafficQueue BELOW.
        // The old note quoted ifc+0x118080 / ifc+0x140090; those are FixUpVehicleContacts'
        // race-car offsets, not the pool's. PhysicalBodyPartPool::UpdateJoinedParts @0x8260D200
        // builds its two queue pointers in the prologue:
        //     0x8260D224 addis r21,r4,3 ; 0x8260D23C addi r21,r21,-0x7FE0
        //         -> r4 + 0x28020 == 163872 == 16 + 1*0x28010  ->  [1]  (WORLD, used first,
        //            `mr r3,r21` @0x8260D510 into the AddContact loop @0x8260D6E8)
        //     0x8260D22C addis r18,r4,5 ; 0x8260D240 addi r18,r18,0x30
        //         -> r4 + 0x50030 == 327728 == 16 + 2*0x28010  ->  [2]  (CAR, `mr r3,r18`
        //            @0x8260D724 into the second AddContact loop @0x8260D930)
        // Those are the same two displacements BrnPhysicalBodyPartPool.cpp's own asm notes and
        // BrnPhysicalBodyPartPool.h's model banner already quote ("maCustomEventQueues[1]/[2]
        // seats -- +163872/+327728"); only this binding was wrong.
        // MEASURED CONSEQUENCE: queue [8] was empty until traffic wave 4 produced the first
        // race-car-vs-traffic potential contact. The moment it did, UpdateJoinedParts drained the
        // race-car/traffic pair as a hinged-part contact, failed the DEFORMABLE_PART owner
        // tripwire (BrnPhysicalBodyPartPool.cpp:247, owner byte 2 == TRAFFIC_VEHICLE) and then
        // indexed maParts[] with a PotentialContact word that is not a part index --
        // 0xC0000005 in UpdateJoinedParts, boot scratch/flow_run/20260823_100207.
        const CustomPotentialContactQueue& GetHingedBodyPartWithWorldQueue() const { return maCustomEventQueues[1]; }
        const CustomPotentialContactQueue& GetHingedBodyPartWithCarQueue()   const { return maCustomEventQueues[2]; }

        // The two DETACHED (no longer hinged) part/wheel-vs-car queues, [3] and [4]. Same
        // ADDITIVE inline pattern as [1]/[2] above, and bound THREE ways over:
        //   * offsets: DeformationManager::BridgeBodyPartCarContactsToSimulation opens on
        //     `ifc + 491584` == 16 + 3*0x28010 and BridgeDetachedWheelCarContactsToSimulation on
        //     `ifc + 655440` == 16 + 4*0x28010;
        //   * the per-queue ContactId owner byte those two bodies stamp into the sim event's
        //     muTag -- 0x03000000 and 0x04000000, the queue index again (the same
        //     index==owner-byte identity the [5]..[13] accessors above are bound by);
        //   * the committed BrnContactId.h enum, whose E_QUEUE_TYPE_DETACHED_BODYPART_WITH_CAR
        //     == 3 and E_QUEUE_TYPE_DETACHED_WHEEL_WITH_CAR == 4 sit exactly after the two
        //     HINGED_BODYPART_WITH_* entries that [1]/[2] carry.
        // NAMES are the recovered accessor names in that same order, as declared right after
        // the two GetHingedBodyPart*Queue entries this class already carries.
        const CustomPotentialContactQueue& GetDetachedBodyPartCarQueue() const { return maCustomEventQueues[3]; }
        const CustomPotentialContactQueue& GetDetachedWheelCarQueue()    const { return maCustomEventQueues[4]; }

        // Three more custom-queue accessors, same
        // ADDITIVE pattern as [6] above -- byte offsets (indices) are asm-proven from
        // PhysicsModule::FixUpVehicleContacts @0x825A6010, which walks:
        //     ifc+0x140090 == 16 + 8*0x28010  ->  maCustomEventQueues[8]   (queue asserts owner
        //         pair (RACECAR, TRAFFIC_VEHICLE) @BrnPhysicsModuleUpdateFunctions.cpp:947)
        //     ifc+0x118080 == 16 + 7*0x28010  ->  maCustomEventQueues[7]   (asserts (RACECAR,
        //         RACECAR) @:975)
        //     ifc+0x10     == 16 + 0*0x28010  ->  maCustomEventQueues[0]   (FILTERED, not
        //         asserted, for (TRAFFIC, TRAFFIC) pairs)
        // NAMES: [8]/[7] carry the DWARF accessor names whose meaning the driver's own owner
        // asserts prove (GetRaceCarWithTrafficQueue :107 / GetRaceCarWithRaceCarQueue :98).
        // [0]'s name is the best-fit DWARF accessor (:113 GetSceneManagerContactQueue -- the
        // driver FILTERS owner pairs instead of asserting them, i.e. the queue holds mixed
        // scene-manager contacts) FLAGGED as unproven, exactly like [6]'s.
        const CustomPotentialContactQueue& GetRaceCarWithTrafficQueue() const { return maCustomEventQueues[8]; }
        const CustomPotentialContactQueue& GetRaceCarWithRaceCarQueue() const { return maCustomEventQueues[7]; }
        const CustomPotentialContactQueue& GetSceneManagerContactQueue() const { return maCustomEventQueues[0]; }
        // DWARF BrnPhysicsModuleIO.h:223 / :210 / :228: the writable overloads FixUpVehicleContacts takes.
        CustomPotentialContactQueue&       GetRaceCarWithTrafficQueue()        { return maCustomEventQueues[8]; }
        CustomPotentialContactQueue&       GetRaceCarWithRaceCarQueue()        { return maCustomEventQueues[7]; }
        CustomPotentialContactQueue&       GetSceneManagerContactQueue()       { return maCustomEventQueues[0]; }

        // Two more custom-queue accessors,
        // same ADDITIVE pattern -- byte offsets (indices) are asm-proven from PhysicsModule::
        // BridgeContactsToSimulation @0x825A99E8, which walks:
        //     ifc+0x168090 == 16 + 9*0x28010  ->  maCustomEventQueues[9]  (loop asserts owner pair
        //         (TRAFFIC_VEHICLE, WORLD) @BrnPhysicsModuleBridgeFunctions.cpp:334/:335)
        //     ifc+0x208110 == 16 + 13*0x28010 ->  maCustomEventQueues[13] (loop asserts owner pair
        //         (TRAFFIC_VEHICLE, TRAFFIC_VEHICLE) @:410/:411)
        // NAMES: the DWARF accessors whose meaning those owner asserts prove
        // (GetTrafficWithWorldQueue :83 / GetTrafficWithTrafficQueue :119). Note the bridge's
        // per-queue ContactId owner byte EQUALS the queue index everywhere it walks a queue
        // ([6]->0x6000000, [7]->0x7..., [8]->0x8..., [9]->0x9..., [13]->0xD...) -- five
        // independent confirmations of the index<->meaning binding.
        const CustomPotentialContactQueue& GetTrafficWithWorldQueue() const { return maCustomEventQueues[9]; }
        const CustomPotentialContactQueue& GetTrafficWithTrafficQueue() const { return maCustomEventQueues[13]; }
        CustomPotentialContactQueue&       GetTrafficWithTrafficQueue()       { return maCustomEventQueues[13]; }   // DWARF BrnPhysicsModuleIO.h:122

        // VehicleManager::DoTrafficWorldContactOrdering @0x825C8F18
        // REWRITES the records of two queues in place, so it needs the DWARF's non-const overloads
        // (BrnPhysicsModuleIO.h:86 GetTrafficWithWorldQueue(), :89/:92 GetSimpleTrafficWithWorldQueue()).
        // Index proof from that body: `a2 + 1474720` == 16 + 9*0x28010 -> [9]; `a2 + 1638576` ==
        // 16 + 10*0x28010 -> [10]. [10] is the SIMPLE/box traffic-world queue -- the same `li r7, 0xA`
        // user tag DoTrafficCarWorldContactGeneration's two CollidePrimitiveListAgainstTriangleList
        // arms pass. (Reference return matches this header's committed accessor style; the DWARF
        // spells them pointer-returning.)
        CustomPotentialContactQueue&       GetTrafficWithWorldQueue()       { return maCustomEventQueues[9]; }
        const CustomPotentialContactQueue& GetSimpleTrafficWithWorldQueue() const { return maCustomEventQueues[10]; }
        CustomPotentialContactQueue&       GetSimpleTrafficWithWorldQueue()       { return maCustomEventQueues[10]; }

        // [11], the SIMPLE-traffic-vs-car queue -- the [10] pair's sibling, and the last custom
        // index without a named view. Bound three ways, exactly like [3]/[4] above:
        //   * offset: PhysicalTrafficManager::AddArticulatedJointContacts' either-half-is-SIMPLE
        //     arm appends at `ifc + 1802432` == 16 + 11 * 0x28010, and reads the full-queue
        //     warning's length field at `ifc + 1802440` == that base + miLength's own +8;
        //   * the committed BrnContactId.h enum, whose E_QUEUE_TYPE_SIMPLE_TRAFFIC_WITH_CAR == 11
        //     sits exactly between the E_QUEUE_TYPE_SIMPLE_TRAFFIC_WITH_WORLD ([10]) and
        //     E_QUEUE_TYPE_TRAFFIC_ARTICULATED_JOINTS ([12]) entries either side of it here;
        //   * its consumer, VehicleManager::BridgeSimpleTrafficWithCarContactsToSimulation -- the
        //     "car" half of the pair of simple-traffic bridges BridgeContactsToSimulation runs
        //     back to back, the "world" half of which drains [10] through the accessor above.
        // NAME is the recovered accessor at that spot in the same declaration order
        // (BrnPhysicsModuleIO.h :116 GetSimpleTrafficWithCarQueue), which the enum entry's own
        // spelling matches word for word. Only the CONST overload is attested for this index
        // (unlike [9]/[10], attested both ways), so only the const one is declared here.
        const CustomPotentialContactQueue& GetSimpleTrafficWithCarQueue() const { return maCustomEventQueues[11]; }

    private:
        const InPotentialContactQueue* mpQueue;                    // +4  :246 (const source queue)
        CustomPotentialContactQueue    maCustomEventQueues[KI_CUSTOM_QUEUE_COUNT]; // +16 :247
    };

    // 0x825E72F0, among the header inlines of the unit that calls it (AddContactResultsToQueue 0x82612F08); its asserts name BrnPhysicsModuleIO.h.
    inline void PotentialContactInterface::AddEvent(const CgsSceneManager::SceneManagerIO::PotentialContact& lEvent)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", "..\\..\\..\\GameSource\\Physics/BrnPhysicsModuleIO.h", 578);
        CGS_ASSERT_AT(mpQueue != 0, "mpQueue != NULL", "..\\..\\..\\GameSource\\Physics/BrnPhysicsModuleIO.h", 579);
        maCustomEventQueues[0].AddEventSafe(lEvent);
    }

    // DWARF :147, header-inline: its assert is BrnPhysicsModuleIO.h:596. ARTIST keeps one copy (0x825E73D0) beside the
    // VehicleManager harvests and expands it in DoRaceCarWorldContactValidation (0x825EBC90..0x825EBD00).
    inline void PotentialContactInterface::AddEvent(u32 luQueueID,
                                                    const CgsSceneManager::SceneManagerIO::PotentialContact& lrEvent)
    {
        CGS_ASSERT_AT(luQueueID < static_cast<u32>(KI_CUSTOM_QUEUE_COUNT),
                      "luQueueID < (uint32_t)E_NUM_CUSTOM_QUEUE_TYPES",
                      "..\\..\\..\\GameSource\\Physics/BrnPhysicsModuleIO.h", 596);

        if (maCustomEventQueues[luQueueID].GetLength() >= 2048 && (CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "PHYSICS WARNING: Run out of space in contact queue "
                                       << luQueueID << "\n";
        }
        maCustomEventQueues[luQueueID].AddEventSafe(lrEvent);
    }
}
}

#ifndef CGS_ARTIST_BRNPHYSICSMODULEIO_H_FILE
#define CGS_ARTIST_BRNPHYSICSMODULEIO_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\BrnPhysicsModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnPhysics { namespace PhysicsModuleIO {
    // X360 0x825A03C8: write-lock tripwire, then a lpQueue != NULL tripwire, then store the
    // supplied const source queue pointer into mpQueue (this+4). The store is unconditional.
    inline void PotentialContactInterface::SetConstQueue(const InPotentialContactQueue* lpQueue)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNPHYSICSMODULEIO_H_FILE, 562);
        CGS_ASSERT_AT(lpQueue != 0, "lpQueue != NULL", CGS_ARTIST_BRNPHYSICSMODULEIO_H_FILE, 563);
        mpQueue = lpQueue;
    }

    // X360 0x825A0498: read-lock tripwire, then a mpQueue != NULL tripwire, then returns the
    // live count of the first custom queue (this+0x18) plus the live count of the const source
    // queue (mpQueue+8).
    inline s32 PotentialContactInterface::GetLength() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNPHYSICSMODULEIO_H_FILE, 620);
        CGS_ASSERT_AT(mpQueue != 0, "mpQueue != NULL", CGS_ARTIST_BRNPHYSICSMODULEIO_H_FILE, 621);
        return maCustomEventQueues[0].GetLength() + mpQueue->GetLength();
    }

    // X360 0x825A0578: checked event accessor across the union of the const input queue (mpQueue)
    // and the 14 inline custom event queues. Read-locked.
    //
    // Assert read-lock; assert mpQueue != NULL; assert liIndex < GetLength(). Then split liIndex on
    // mpQueue->GetLength() (miLength @ +8): indices below it read from mpQueue; the remainder
    // indexes the custom-queue aggregate at this+0x10 (&maCustomEventQueues[0]) -- the X360 makes a
    // SINGLE GetEvent(remainder) call on the first custom queue, which reads across the contiguous
    // inline queues by design.
    inline const CgsSceneManager::SceneManagerIO::PotentialContact&
    PotentialContactInterface::GetEvent(s32 liIndex) const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNPHYSICSMODULEIO_H_FILE, 637);
        CGS_ASSERT_AT(mpQueue != 0, "mpQueue != NULL", CGS_ARTIST_BRNPHYSICSMODULEIO_H_FILE, 638);
        CGS_ASSERT_AT(liIndex < GetLength(), "liIndex < GetLength()", CGS_ARTIST_BRNPHYSICSMODULEIO_H_FILE, 639);

        if (liIndex < mpQueue->GetLength())
        {
            return mpQueue->GetEvent(liIndex);
        }
        return maCustomEventQueues[0].GetEvent(liIndex - mpQueue->GetLength());
    }

    // X360 0x825A06A0 (DWARF :159; ADDED 2026-08-06, bridge de-facade wave): the ContactId-
    // keyed accessor. GetQueueId() carries its own bounds tripwire (BrnContactId.h:171, fired
    // inline in the X360 body); a non-zero queue id indexes maCustomEventQueues[qid] directly
    // (asm: this + 163856*qid + 16) with the fire-and-continue length tripwire
    // (BrnPhysicsModuleIO.h:674) before the queue's own checked GetEvent; queue id 0 routes
    // through GetEvent(s32) @0x825A0578 (the mpQueue/custom split). Sole caller:
    // PhysicsModule::ProcessContactSpy @0x825AB5A4, resolving a spy's muTag.
    inline const CgsSceneManager::SceneManagerIO::PotentialContact&
    PotentialContactInterface::GetEvent(ContactId lContactId) const
    {
        // The locals are named by ARTIST's own assert text ("lu16EventIndex < maCustomEventQueues[leQueueId]...",
        // header line 674).
        const ECustomQueueTypes leQueueId = lContactId.GetQueueId();
        const u16 lu16EventIndex = lContactId.GetEventIndex();

        if (leQueueId == E_QUEUE_TYPE_EXTERNAL_FROM_SCENE_CONTACTS)
        {
            return GetEvent(lu16EventIndex);
        }

        CGS_ASSERT_AT(lu16EventIndex < maCustomEventQueues[leQueueId].GetLength(),
                      "lu16EventIndex < maCustomEventQueues[leQueueId].GetLength()",
                      CGS_ARTIST_BRNPHYSICSMODULEIO_H_FILE, 674);
        return maCustomEventQueues[leQueueId].GetEvent(lu16EventIndex);
    }
}}
