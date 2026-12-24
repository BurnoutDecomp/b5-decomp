#include "GameSource/Physics/BrnPhysicsModule.h"
#include "GameSource/World/EntityModules/PropEntityModule/BrnPropZoneManager.h"   // ARTIST 0x82CD1524, the unity's last start-up constant

#include <cstdlib>                                                            // getenv (the [spy-owners] BRN_SHOWTIME_WATCH histogram)
#include "GameShared/GameClasses/Core/CgsAssert.h"                            // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                   // ARTIST assert locations

// ARTIST's __FILE__ for this file, compiled through the BrnPhysicsUnity unity file (the string
// ProcessContactSpies loads at 0x825B031C/0x825B0330); every `// :NNNN` below is ARTIST's li r5.
#define KAC_BRIDGE_FUNCTIONS_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/BrnPhysicsModuleBridgeFunctions.cpp"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                    // CgsDev::Log::gpDebugPrint, CgsDev::Message::gxMessageFilterFlags
#include "GameShared/GameClasses/Physics/CgsPhysicsSimulationModuleIO.h"      // sim IO buffers + OutContactSpy / InAddPotentialContact
#include "GameShared/GameClasses/SceneManager/SharedIO/CgsPotentialContact.h" // CgsSceneManager::SceneManagerIO::PotentialContact (+SwapEntityOrder)
#include "GameSource/Physics/BrnPhysicsModuleIO.h"                            // PhysicsModuleIO::OutputBuffer (GetContactSpyInterface)
#include "GameSource/Physics/BrnPhysicsModuleIO_PotentialContactInterface.h"  // PhysicsModuleIO::PotentialContactInterface (GetEvent(ContactId))
#include "GameSource/Physics/VehicleManager/BrnVehicleManagerIO.h"            // Vehicle::VehicleManagerOutputBuffer (the two _PostPhysics/ToOutput bridges, 2026-08-09)
#include "GameSource/Physics/ContactSpies/BrnContactId.h"                     // BrnPhysics::ContactId
#include "GameSource/Physics/ContactSpies/BrnContactSpyData.h"                // ContactSpyData (typed queues + run lists + AddContact)
#include "GameSource/Physics/ContactSpies/BrnContactSpyEvents.h"              // BaseContact/RaceCarContact/... event records
#include "GameSource/Physics/ContactSpies/BrnContactSpyQueue.h"               // ContactSpyQueue<T,N>::SortAndCreateRunList<K> (decl)
#include "GameSource/Physics/ContactSpies/BrnContactSpyRunList.h"             // ContactSpyRunList<N>
#include "GameSource/World/BrnEntityTypes.h"                                  // BrnWorld::EEntityTypeID enumerators
#include "rw/math/vpu/vector3_operation.h"                                    // Normalize / Magnitude / IsValid (BridgeContactsToSimulation)
#define CGS_ARTIST_BRNCONTACTID_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\ContactSpies/BrnContactId.h"
// =====================================================================================================
// BrnPhysics::PhysicsModule -- contact-spy bridge slice (X360 ARTIST build).
//
// Home: GameSource/Physics/BrnPhysicsModuleBridgeFunctions.cpp (DWARF-attested TU for the private
// BridgeContactsToSimulation / ProcessContactSpies / ProcessContactSpy / StoreContact /
// ValidateSimulationContacts driver methods of BrnPhysics::PhysicsModule; each body below carries
// its DWARF TU line).
//
// DE-FACADED 2026-08-06. This TU's previous revision reconstructed six of these bodies as RAW
// FREE FUNCTIONS over u8* ("FACADE MODEL": PhysicsModule_BridgeSimulationToOutput(u8*, ...)) --
// no real caller could ever dispatch them, and a trial mount produced 18 LNK2019 against helper
// facades no TU defines. Every type the slice touches is homed now (OutContactSpy / the
// ContactSpyData aggregate / ContactSpyInterface / the PotentialContactInterface / the sim IO
// buffers), so the bodies below are the REAL private members against the REAL headers, and every
// console byte offset in the old facade is replaced by the named member whose pinned seat it was:
//     module+0x2ECF0 -> mContactData          module+0x4CBA0 -> mDeformationManager
//     module+0x4AA0  -> mVehicleManager       module+0x63630 -> mPropManager
//     module+0x2BE40 -> mVehicleManager.GetDiscardedContacts()
//     contactData+0x00000/0x070A0/0x106C0/0x167E0 + run lists -> the typed queue/run-list members
//
// TWO FACADE MISREADINGS CORRECTED AGAINST THE ASM (dossier bridge_dossier.txt, re-read):
//   * ProcessContactSpy stores EVERY surviving contact TWICE -- the id-assert paths and the
//     deformation-fixup paths all fall into the same store/swap/store tail (0x825AB87C..0x825AB958,
//     no branch between) -- the facade emitted the second store only for the deformable paths.
//   * The between-stores mutation is SwapEntityOrder() on BOTH records (swap points A/B, swap ids,
//     negate mNormal; the potential contact also swaps its poly tags + primitive indices). The
//     facade negated the wrong rows (image+0x00 / spy+0x40) and "swapped" spy+0x28<->+0x30 -- a
//     straddle of mNormal's tail and mPointOnA's head that corresponds to no field pair.
//
// The out-of-line callees keep their own homes: the four SortAndCreateRunList instantiation TUs,
// BaseContact::Construct (BrnContactSpyEvents.cpp), ContactSpyData::AddContact overloads
// (BrnContactSpyData.cpp), the DeformationManager fixups/creators (BrnDeformationManager_Contacts
// .cpp), PropManager::CreateContactEvent (BrnPropManager.cpp), VehicleManager::
// ValidateSimulationContacts (BrnVehicleManager_ValidateSimulationContacts.cpp), and the
// header-inline BaseEventQueue accessors.
// =====================================================================================================

namespace BrnPhysics
{
    using CgsPhysics::PhysicsSimulationIO::OutContactSpy;
    using CgsPhysics::PhysicsSimulationIO::InAddPotentialContact;
    using CgsSceneManager::SceneManagerIO::PotentialContact;

    namespace
    {
        // The entity-type-owner histogram width baked into CheckContactQueueSize @0x825A1100
        // (`li r9, 0x23` loop bound + the two `cmplwi ..., 0x23` bound asserts). FLAGGED
        // DISCREPANCY, carried not smoothed: the assert strings spell it
        // "BrnWorld::E_ENTITYTYPE_COUNT", but the DecFIGS (PS3) DWARF enum pins
        // E_ENTITYTYPE_COUNT == 34 (the committed BrnEntityTypes.h). The X360 image bakes 35 in
        // all three places, so 35 is what this build uses -- the asm literal wins over both the
        // string and the PS3 enum.
        const s32 KI_X360_ENTITYTYPE_HISTOGRAM_WIDTH = 35;   // 0x23

        // Owner byte of an 8-byte packed id/handle word (the high byte of its high dword --
        // `srdi 32 ; srwi 24` everywhere in this TU).
        // The ids are DWARF CgsPhysics::RigidBodyId (kept u64 in the event records); the owner
        // is RigidBodyId::GetEntityIDOwner, i.e. GetEntityId() (>> 32) then its owner byte
        // (>> 24), as ValidateSimulationContacts 0x825A13EC..0x825A13F8 shows.
        inline u32 GetIdOwner(u64 lu64Id) { return CgsPhysics::RigidBodyId(lu64Id).GetEntityIDOwner(); }
    }

    // =================================================================================================
    // BrnPhysics::PhysicsModule::ProcessContactSpies  @0x825B0300   (TU line :1049)
    //
    // For every raw contact spy in the queue, resolve it via ProcessContactSpy (spy passed BY VALUE
    // -- the X360's seven-qword register image + 0x38-byte stack tail ARE that by-value copy), then
    // sort each of the four typed contact queues and build its run list. The VecFloat time step
    // (v127) is preserved across the loop and forwarded unchanged.
    // =================================================================================================
    void PhysicsModule::ProcessContactSpies(
        const CgsPhysics::PhysicsSimulationIO::OutputBuffer::OutContactSpyQueue* lpRawContactSpies,
        const PhysicsModuleIO::PotentialContactInterface* lpPotentialContactsInterface,
        const Props::PropRaceCarContactBuffer* lpPropRaceCarContactBuffer,
        VecFloat lvfTimeStep )
    {
        CGS_ASSERT_AT(lpRawContactSpies != 0, "lpRawContactSpies != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 1051);                     // :1051
        CGS_ASSERT_AT(lpPotentialContactsInterface != 0, "lpPotentialContactsInterface != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 1052); // :1052

        for (s32 liIndex = 0; liIndex < lpRawContactSpies->GetLength(); ++liIndex)
        {
            // BaseEventQueue<OutContactSpy>::GetEvent(s32) const @0x8259D470, then the by-value
            // copy into the callee (the X360 ld r4..r10 + 0x38-byte memcpy).
            ProcessContactSpy(lpRawContactSpies->GetEvent(liIndex),
                              lpPotentialContactsInterface,
                              lpPropRaceCarContactBuffer,
                              lvfTimeStep);
        }

        // Sort + build the four typed run lists (the four explicit SortAndCreateRunList
        // instantiations, called on the queue/run-list pairs at their pinned ContactSpyData
        // seats through the aggregate's own DWARF method -- inlined here on the console).
        mContactData.SortQueuesByEntityId();
    }

    // =================================================================================================
    // BrnPhysics::PhysicsModule::ProcessContactSpy  @0x825AB4D8   (TU line :1094)
    //
    // Resolve one raw contact spy: reject illegal traffic<->car / world<->traffic pairs, fetch the
    // matching potential-contact record by the spy's muTag (a packed ContactId), apply the
    // deformation-manager wheel/body-part fix-up for deformable-part-vs-vehicle pairs (dropping the
    // contact when the fixup says so), assert entity-id/owner consistency for the world/car/traffic
    // pairs, then store the contact TWICE: as-is, and A/B-swapped with negated normals (the inlined
    // OutContactSpy::SwapEntityOrder + PotentialContact::SwapEntityOrder pair between the two
    // StoreContact calls -- asm 0x825AB87C..0x825AB958, one straight-line tail for ALL paths).
    // =================================================================================================
    void PhysicsModule::ProcessContactSpy(
        OutContactSpy lRawContact,
        const PhysicsModuleIO::PotentialContactInterface* lpPotentialContactsInterface,
        const Props::PropRaceCarContactBuffer* lpPropRaceCarContactBuffer,
        VecFloat lvfTimeStep )
    {
        CGS_ASSERT_AT(lpPotentialContactsInterface != 0, "lpPotentialContactsInterface != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 1096);

        PotentialContact lPotentialContact;
        ContactId lContactId;

        BrnWorld::EEntityTypeID leEntityTypeA = static_cast<BrnWorld::EEntityTypeID>(lRawContact.mIDA.GetEntityIDOwner());
        BrnWorld::EEntityTypeID leEntityTypeB = static_cast<BrnWorld::EEntityTypeID>(lRawContact.mIDB.GetEntityIDOwner());

        CGS_ASSERT_AT(!( leEntityTypeA == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE && leEntityTypeB == BrnWorld::E_ENTITYTYPE_RACECAR ),
            "!( leEntityTypeA == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE && leEntityTypeB == BrnWorld::E_ENTITYTYPE_RACECAR )", KAC_BRIDGE_FUNCTIONS_FILE, 1108);
        CGS_ASSERT_AT(!( leEntityTypeA == BrnWorld::E_ENTITYTYPE_WORLD && leEntityTypeB == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE ),
            "!( leEntityTypeA == BrnWorld::E_ENTITYTYPE_WORLD && leEntityTypeB == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE )", KAC_BRIDGE_FUNCTIONS_FILE, 1112);

        lContactId = ContactId(lRawContact.muTag);
        lPotentialContact = lpPotentialContactsInterface->GetEvent(lContactId);

        if ((leEntityTypeA == BrnWorld::E_ENTITYTYPE_RACECAR_DEFORMABLE_PART || leEntityTypeA == BrnWorld::E_ENTITYTYPE_TRAFFIC_DEFORMABLE_PART)
            && (leEntityTypeB == BrnWorld::E_ENTITYTYPE_PROP_COLLISION_RACECAR || leEntityTypeB == BrnWorld::E_ENTITYTYPE_PROP_COLLISION_TRAFFIC))
        {
            if (!mDeformationManager.FixupBodyPartVehicleContact(&lPotentialContact))
            {
                return;
            }
        }
        else if ((leEntityTypeA == BrnWorld::E_ENTITYTYPE_DETACHED_RACECAR_WHEEL || leEntityTypeA == BrnWorld::E_ENTITYTYPE_DETACHED_TRAFFIC_WHEEL)
            && (leEntityTypeB == BrnWorld::E_ENTITYTYPE_PROP_COLLISION_RACECAR || leEntityTypeB == BrnWorld::E_ENTITYTYPE_PROP_COLLISION_TRAFFIC))
        {
            if (!mDeformationManager.FixupWheelVehicleContact(&lPotentialContact))
            {
                return;
            }
        }
        else
        {
            if ((leEntityTypeA == BrnWorld::E_ENTITYTYPE_WORLD && leEntityTypeB == BrnWorld::E_ENTITYTYPE_RACECAR)
                || (leEntityTypeB == BrnWorld::E_ENTITYTYPE_WORLD && leEntityTypeA == BrnWorld::E_ENTITYTYPE_RACECAR))
            {
                CGS_ASSERT_AT(lRawContact.mIDA.GetEntityId() == lPotentialContact.muVolumeInstanceIdA.GetEntityId(),
                    "lRawContact.mIDA.GetEntityId() == lPotentialContact.muVolumeInstanceIdA.GetEntityId()", KAC_BRIDGE_FUNCTIONS_FILE, 1151);
                CGS_ASSERT_AT(lRawContact.mIDB.GetEntityId() == lPotentialContact.muVolumeInstanceIdB.GetEntityId(),
                    "lRawContact.mIDB.GetEntityId() == lPotentialContact.muVolumeInstanceIdB.GetEntityId()", KAC_BRIDGE_FUNCTIONS_FILE, 1152);
            }
            else if (leEntityTypeA == BrnWorld::E_ENTITYTYPE_RACECAR && leEntityTypeB == BrnWorld::E_ENTITYTYPE_RACECAR)
            {
                CGS_ASSERT_AT(lRawContact.mIDA.GetEntityId() == lPotentialContact.muVolumeInstanceIdA.GetEntityId(),
                    "lRawContact.mIDA.GetEntityId() == lPotentialContact.muVolumeInstanceIdA.GetEntityId()", KAC_BRIDGE_FUNCTIONS_FILE, 1156);
                CGS_ASSERT_AT(lRawContact.mIDB.GetEntityId() == lPotentialContact.muVolumeInstanceIdB.GetEntityId(),
                    "lRawContact.mIDB.GetEntityId() == lPotentialContact.muVolumeInstanceIdB.GetEntityId()", KAC_BRIDGE_FUNCTIONS_FILE, 1157);
            }
            else if (leEntityTypeA == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE && leEntityTypeB == BrnWorld::E_ENTITYTYPE_WORLD)
            {
                CGS_ASSERT_AT(lRawContact.mIDA.GetEntityIDOwner() == lPotentialContact.muVolumeInstanceIdA.GetEntityIDOwner(),
                    "lRawContact.mIDA.GetEntityIDOwner() == lPotentialContact.muVolumeInstanceIdA.GetEntityIDOwner()", KAC_BRIDGE_FUNCTIONS_FILE, 1161);
                CGS_ASSERT_AT(lRawContact.mIDB.GetEntityIDOwner() == lPotentialContact.muVolumeInstanceIdB.GetEntityIDOwner(),
                    "lRawContact.mIDB.GetEntityIDOwner() == lPotentialContact.muVolumeInstanceIdB.GetEntityIDOwner()", KAC_BRIDGE_FUNCTIONS_FILE, 1162);
            }
            else if (leEntityTypeA == BrnWorld::E_ENTITYTYPE_RACECAR && leEntityTypeB == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)
            {
                CGS_ASSERT_AT(lRawContact.mIDA.GetEntityIDOwner() == lPotentialContact.muVolumeInstanceIdA.GetEntityIDOwner(),
                    "lRawContact.mIDA.GetEntityIDOwner() == lPotentialContact.muVolumeInstanceIdA.GetEntityIDOwner()", KAC_BRIDGE_FUNCTIONS_FILE, 1166);
                CGS_ASSERT_AT(lRawContact.mIDB.GetEntityIDOwner() == lPotentialContact.muVolumeInstanceIdB.GetEntityIDOwner(),
                    "lRawContact.mIDB.GetEntityIDOwner() == lPotentialContact.muVolumeInstanceIdB.GetEntityIDOwner()", KAC_BRIDGE_FUNCTIONS_FILE, 1167);
            }
        }

        StoreContact(&lRawContact, &lPotentialContact, lpPropRaceCarContactBuffer);

        lRawContact.SwapEntityOrder();
        lPotentialContact.SwapEntityOrder();

        StoreContact(&lRawContact, &lPotentialContact, lpPropRaceCarContactBuffer);
    }

    // =================================================================================================
    // BrnPhysics::PhysicsModule::StoreContact  @0x825A5DB0   (TU line :1206)
    //
    // Store one resolved contact into mContactData, dispatched on the raw contact's A-side entity
    // owner (an 11-case jump table on owner-1):
    //   RACECAR(1) / PROP_COLLISION_RACECAR(11)  -> BaseContact::Construct + AddContact(RaceCarContact)
    //   TRAFFIC_VEHICLE(2)                       -> BaseContact::Construct + AddContact(TrafficContact)
    //   PROP(3)                                  -> prefill + PropManager::CreateContactEvent +
    //                                               the prop/racecar-vs-traffic B-id patch +
    //                                               AddContact(PropContact)
    //   RACECAR/TRAFFIC_DEFORMABLE_PART(6,7)     -> Construct + CreateDetachedPartContactEvent +
    //                                               AddContact(PhysicalCarPartContact)
    //   DETACHED_*_WHEEL(9,10)                   -> Construct + CreateDetachedWheelContactEvent +
    //                                               AddContact(PhysicalCarPartContact)
    //   everything else (0,4,5,8,12+)            -> dropped (jump-table default; the console's own
    //                                               choice, not a reconstruction gap)
    // =================================================================================================
    void PhysicsModule::StoreContact(
        const OutContactSpy* lpRawContact,
        const PotentialContact* lpPotentialContact,
        const Props::PropRaceCarContactBuffer* /*lpPropRaceCarContactBuffer*/ )
    {
        CGS_ASSERT_AT(lpRawContact != 0, "lpRawContact != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 1208);               // :1208
        CGS_ASSERT_AT(lpPotentialContact != 0, "lpPotentialContact != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 1209);   // :1209

        switch (GetIdOwner(lpRawContact->mIDA))
        {
            case 1u:    // E_ENTITYTYPE_RACECAR
            case 11u:   // E_ENTITYTYPE_PROP_COLLISION_RACECAR
            {
                ContactSpy::RaceCarContact lRaceCarContact;                                  // :1216
                lRaceCarContact.Construct(lpRawContact, lpPotentialContact);
                mContactData.AddContact(lRaceCarContact);
                break;
            }

            case 2u:    // E_ENTITYTYPE_TRAFFIC_VEHICLE
            {
                ContactSpy::TrafficContact lTrafficContact;                                  // :1226
                lTrafficContact.Construct(lpRawContact, lpPotentialContact);
                mContactData.AddContact(lTrafficContact);
                break;
            }

            case 6u:    // E_ENTITYTYPE_RACECAR_DEFORMABLE_PART
            case 7u:    // E_ENTITYTYPE_TRAFFIC_DEFORMABLE_PART
            {
                ContactSpy::PhysicalCarPartContact lPartContact;                             // :1238
                lPartContact.Construct(lpRawContact, lpPotentialContact);
                mDeformationManager.CreateDetachedPartContactEvent(&lPartContact, lpRawContact, lpPotentialContact);
                mContactData.AddContact(lPartContact);
                break;
            }

            case 9u:    // E_ENTITYTYPE_DETACHED_RACECAR_WHEEL
            case 10u:   // E_ENTITYTYPE_DETACHED_TRAFFIC_WHEEL
            {
                ContactSpy::PhysicalCarPartContact lPartContact;                             // :1254
                lPartContact.Construct(lpRawContact, lpPotentialContact);
                mDeformationManager.CreateDetachedWheelContactEvent(&lPartContact, lpRawContact, lpPotentialContact);
                mContactData.AddContact(lPartContact);
                break;
            }

            case 3u:    // E_ENTITYTYPE_PROP
            {
                ContactSpy::PropContact lPropContact;                                        // :1269
                lPropContact.mEntityIdA     = 0;
                lPropContact.mEntityIdB     = 0;
                lPropContact.mCollisionTagB.Construct();
                lPropContact.mFrictionStress.SetZero();
                lPropContact.mNormalStress.SetZero();
                lPropContact.mNormal.SetZero();
                lPropContact.mPointOnA.SetZero();
                lPropContact.mPointOnB.SetZero();

                mPropManager.CreateContactEvent(&lPropContact, lpRawContact, lpPotentialContact);

                if ((GetIdOwner(lpRawContact->mIDB) == 11u &&
                     lpPotentialContact->muVolumeInstanceIdB.GetEntityId().GetOwner() == 1u) ||
                    (GetIdOwner(lpRawContact->mIDB) == 12u &&
                     lpPotentialContact->muVolumeInstanceIdB.GetEntityId().GetOwner() == 2u))
                {
                    lPropContact.mEntityIdB = lpPotentialContact->muVolumeInstanceIdB.GetEntityId();
                }

                mContactData.AddContact(lPropContact);
                break;
            }

            default:
                // Owners 0 (world), 4 (trigger), 5 (world graphics), 8 (racecar wheel) and >= 12:
                // the console's jump-table default -- no contact is stored.
                break;
        }
    }

    // =================================================================================================
    // BrnPhysics::PhysicsModule::ValidateSimulationContacts  @0x825A1368   (TU line :604)
    //
    // Validate each queued simulation contact's entity-type pair, then hand the queue to the
    // vehicle manager for its own validation pass.
    // =================================================================================================
    void PhysicsModule::ValidateSimulationContacts(
        const CgsPhysics::PhysicsSimulationIO::InputBuffer::InAddContactQueue* lpContactQueue )
    {
        CGS_ASSERT_AT(lpContactQueue != 0, "lpContactQueue != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 608);   // :608

        for (s32 liIndex = 0; liIndex < lpContactQueue->GetLength(); ++liIndex)
        {
            // The X360 copies the 80-byte event to the stack (ctr = 10) before reading the ids.
            const InAddPotentialContact lContact = lpContactQueue->GetEvent(liIndex);

            ValidateSimulationContactTypes(
                static_cast<BrnWorld::EEntityTypeID>(GetIdOwner(lContact.mIDA)),
                static_cast<BrnWorld::EEntityTypeID>(GetIdOwner(lContact.mIDB)));
        }

        mVehicleManager.ValidateSimulationContacts(lpContactQueue);
    }

    // =================================================================================================
    // BrnPhysics::PhysicsModule::ValidateSimulationContactTypes  @0x8259C3F8   (TU line :649)
    //
    // The per-pair entity-type legality matrix: a 13-case switch on type A, each case asserting
    // type B against its legal set with equality chains in ARTIST's order (signed compares, cmpwi).
    // Every failing arm streams "... with entity B of type " << B through the shared message buffer
    // and fires at the recorded line (662, 670, 679, 695, 702, 712, 722, 732, 743, 755, 767; the
    // default arm streams type A at 773). The declaration is STATIC (see the header).
    // =================================================================================================
    void PhysicsModule::ValidateSimulationContactTypes( BrnWorld::EEntityTypeID leEntityTypeA,
                                                        BrnWorld::EEntityTypeID leEntityTypeB )
    {
        switch (leEntityTypeA)
        {
            case 0:   // WORLD
                CGS_ASSERT_STREAM_AT(leEntityTypeB == 3 || leEntityTypeB == 2 || leEntityTypeB == 6 || leEntityTypeB == 7 || leEntityTypeB == 8 || leEntityTypeB == 9 || leEntityTypeB == 10,
                                     "Bridging invalid WORLD contact to simulation with entity B of type " << leEntityTypeB,
                                     KAC_BRIDGE_FUNCTIONS_FILE, 662);
                break;

            case 1:   // RACECAR
                CGS_ASSERT_STREAM_AT(leEntityTypeB == 3 || leEntityTypeB == 2,
                                     "Bridging invalid RACECAR contact to simulation with entity B of type " << leEntityTypeB,
                                     KAC_BRIDGE_FUNCTIONS_FILE, 670);
                break;

            case 2:   // TRAFFIC_VEHICLE
                CGS_ASSERT_STREAM_AT(leEntityTypeB == 0 || leEntityTypeB == 1 || leEntityTypeB == 2,
                                     "Bridging invalid TRAFFIC_VEHICLE contact to simulation with entity B of type " << leEntityTypeB,
                                     KAC_BRIDGE_FUNCTIONS_FILE, 679);
                break;

            case 3:   // PROP
                CGS_ASSERT_STREAM_AT(leEntityTypeB == 0 || leEntityTypeB == 3 || leEntityTypeB == 6 || leEntityTypeB == 7 || leEntityTypeB == 8 || leEntityTypeB == 9 || leEntityTypeB == 10 || leEntityTypeB == 11 || leEntityTypeB == 1 || leEntityTypeB == 12,
                                     "Bridging invalid PROP contact to simulation with entity B of type " << leEntityTypeB,
                                     KAC_BRIDGE_FUNCTIONS_FILE, 695);
                break;

            case 4:   // TRIGGER / WORLD_GRAPHICS: never legal
            case 5:
                CGS_FAIL_STREAM_AT("Bridging trigger or world graphics contact to simulation with entity B of type " << leEntityTypeB,
                                   KAC_BRIDGE_FUNCTIONS_FILE, 702);
                break;

            case 6:   // RACECAR_DEFORMABLE_PART
                CGS_ASSERT_STREAM_AT(leEntityTypeB == 0 || leEntityTypeB == 11 || leEntityTypeB == 12 || leEntityTypeB == 3,
                                     "Bridging invalid RACECAR_DEFORMABLE_PART contact to simulation with entity B of type " << leEntityTypeB,
                                     KAC_BRIDGE_FUNCTIONS_FILE, 712);
                break;

            case 7:   // TRAFFIC_DEFORMABLE_PART
                CGS_ASSERT_STREAM_AT(leEntityTypeB == 0 || leEntityTypeB == 11 || leEntityTypeB == 12 || leEntityTypeB == 3,
                                     "Bridging invalid TRAFFIC_DEFORMABLE_PART contact to simulation with entity B of type " << leEntityTypeB,
                                     KAC_BRIDGE_FUNCTIONS_FILE, 722);
                break;

            case 8:   // RACECAR_WHEEL
                CGS_ASSERT_STREAM_AT(leEntityTypeB == 0 || leEntityTypeB == 11 || leEntityTypeB == 12 || leEntityTypeB == 3,
                                     "Bridging invalid RACECAR_WHEEL contact to simulation with entity B of type " << leEntityTypeB,
                                     KAC_BRIDGE_FUNCTIONS_FILE, 732);
                break;

            case 9:   // DETACHED_*_WHEEL
            case 10:
                CGS_ASSERT_STREAM_AT(leEntityTypeB == 0 || leEntityTypeB == 11 || leEntityTypeB == 12 || leEntityTypeB == 3,
                                     "Bridging invalid DETACHED_WHEEL contact to simulation with entity B of type " << leEntityTypeB,
                                     KAC_BRIDGE_FUNCTIONS_FILE, 743);
                break;

            case 11:  // PROP_COLLISION_RACECAR
                CGS_ASSERT_STREAM_AT(leEntityTypeB == 3 || leEntityTypeB == 6 || leEntityTypeB == 7 || leEntityTypeB == 8 || leEntityTypeB == 9 || leEntityTypeB == 10,
                                     "Bridging invalid PROP_COLLISION_RACECAR contact to simulation with entity B of type " << leEntityTypeB,
                                     KAC_BRIDGE_FUNCTIONS_FILE, 755);
                break;

            case 12:  // PROP_COLLISION_TRAFFIC
                CGS_ASSERT_STREAM_AT(leEntityTypeB == 3 || leEntityTypeB == 6 || leEntityTypeB == 7 || leEntityTypeB == 8 || leEntityTypeB == 9 || leEntityTypeB == 10,
                                     "Bridging invalid PROP_COLLISION_TRAFFIC contact to simulation with entity B of type " << leEntityTypeB,
                                     KAC_BRIDGE_FUNCTIONS_FILE, 767);
                break;

            default:
                CGS_FAIL_STREAM_AT("Invalid entity type: " << leEntityTypeA,
                                   KAC_BRIDGE_FUNCTIONS_FILE, 773);
                break;
        }
    }

    // =================================================================================================
    // BrnPhysics::PhysicsModule::BridgeVehicleManagerRequestsToSimulation  @0x825AB968  (TU line :1313)
    //
    // Forward the vehicle manager's per-frame joint requests into the simulation input buffer.
    // Only the remove-joint queue is bridged here; the add-joint queue must already be empty.
    // =================================================================================================
    void PhysicsModule::BridgeVehicleManagerRequestsToSimulation(
        CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimModuleInputBuffer,
        const Vehicle::VehicleOutputRequestInterface* lpRequestInterface )
    {
        CGS_ASSERT_AT(lpSimModuleInputBuffer != 0, "lpSimModuleInputBuffer != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 1315);   // :1315
        CGS_ASSERT_AT(lpRequestInterface != 0, "lpRequestInterface != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 1316);           // :1316

        CGS_ASSERT_AT(lpRequestInterface->GetAddJointQueue()->GetLength() == 0, "lpRequestInterface->GetAddJointQueue()->GetLength() == 0", KAC_BRIDGE_FUNCTIONS_FILE, 1322);            // :1322

        // AppendRemoveJointQueue<10> @0x825A8678 (the header template instantiation).
        lpSimModuleInputBuffer->AppendRemoveJointQueue<10>(lpRequestInterface->GetRemoveJointQueue());
    }

    // =================================================================================================
    // BrnPhysics::PhysicsModule::CheckContactQueueSize  @0x825A1100   (TU line :552)
    //
    // Diagnostics-only. Fires ONLY when the simulation contact queue is full (miLength ==
    // miMaxLength): tally every queued contact's two entity-type owners into a per-owner
    // histogram, dump the histogram to the debug log, then assert "Contact Queue is full".
    // No-op when the queue is not full. (One parameter per the DWARF; the old facade's third
    // `luOwnerId` argument was a decompiler register artifact -- re-confirmed against the asm:
    // the queue arrives in the SECOND argument register and the first, the `this` slot, is dead
    // on entry, so there is exactly one parameter.)
    //
    // The bucket index is the owner byte scaled to the s32 stride (the console folds the shift
    // and the *4 into one rotate-and-mask), both bound asserts are here with their own owner, the
    // tally skips a zero-length queue, the report loop re-tests the message filter every row, and
    // the width is 35 in all three places.
    // =================================================================================================
    void PhysicsModule::CheckContactQueueSize(
        const CgsPhysics::PhysicsSimulationIO::InputBuffer::InAddContactQueue* lpContactQueue )
    {
        if (lpContactQueue->GetLength() != lpContactQueue->GetMaxLength())
        {
            return;   // queue not full -- nothing to report
        }

        // Per-entity-type-owner contact histogram (each contact feeds two owner buckets). DWARF
        // (_compile/BrnPhysicsUnity.cpp) locals: laiContactCounts :559, liOwnerIndex :560 (the
        // clearing loop; ARTIST 0x825A1124..0x825A1138 stores 35 zero words), liContactIndex :566,
        // lpContactEvent :568. Each bucket is incremented unconditionally after its assert
        // (ARTIST 0x825A11BC / 0x825A11F8): no bounds guard.
        s32 laiContactCounts[KI_X360_ENTITYTYPE_HISTOGRAM_WIDTH];
        for (s32 liOwnerIndex = 0; liOwnerIndex < KI_X360_ENTITYTYPE_HISTOGRAM_WIDTH; ++liOwnerIndex)
        {
            laiContactCounts[liOwnerIndex] = 0;
        }

        for (s32 liContactIndex = 0; liContactIndex < lpContactQueue->GetLength(); ++liContactIndex)
        {
            const InAddPotentialContact* lpContactEvent = &lpContactQueue->GetEvent(liContactIndex);

            CGS_ASSERT_AT(GetIdOwner(lpContactEvent->mIDA) < static_cast<u32>(KI_X360_ENTITYTYPE_HISTOGRAM_WIDTH), "lpContactEvent->mIDA.GetEntityIDOwner() < BrnWorld::E_ENTITYTYPE_COUNT", KAC_BRIDGE_FUNCTIONS_FILE, 570);   // :570
            laiContactCounts[GetIdOwner(lpContactEvent->mIDA)]++;

            CGS_ASSERT_AT(GetIdOwner(lpContactEvent->mIDB) < static_cast<u32>(KI_X360_ENTITYTYPE_HISTOGRAM_WIDTH), "lpContactEvent->mIDB.GetEntityIDOwner() < BrnWorld::E_ENTITYTYPE_COUNT", KAC_BRIDGE_FUNCTIONS_FILE, 573);   // :573
            laiContactCounts[GetIdOwner(lpContactEvent->mIDB)]++;
        }

        for (s32 liOwnerIndex = 0; liOwnerIndex < KI_X360_ENTITYTYPE_HISTOGRAM_WIDTH; ++liOwnerIndex)
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "Owner id: " << liOwnerIndex
                                           << " Contact count: " << laiContactCounts[liOwnerIndex] << "\n";
            }
        }

        CGS_FAIL_AT("Contact Queue is full\n", KAC_BRIDGE_FUNCTIONS_FILE, 583);   // :583
    }

    // =================================================================================================
    // BrnPhysics::PhysicsModule::BridgeSimulationToOutput  @0x825B0448   (TU line :832)
    //
    // End-of-frame bridge: resolve every contact spy the simulation produced into mContactData
    // (via ProcessContactSpies), drain the vehicle manager's discarded-contact queue into that
    // data's discarded-contact queue, then publish mContactData through the output buffer's
    // contact-spy interface. The VecFloat time step rides through unchanged (v127).
    // =================================================================================================
    void PhysicsModule::BridgeSimulationToOutput(
        PhysicsModuleIO::OutputBuffer* lpOutputBuffer,
        const PhysicsModuleIO::PotentialContactInterface* lpPotentialContactsInterface,
        const Props::PropRaceCarContactBuffer* lpPropRaceCarContactBuffer,
        const CgsPhysics::PhysicsSimulationIO::OutputBuffer* lpSimModuleOutputBuffer,
        VecFloat lvfTimeStep )
    {
        CGS_ASSERT_AT(lpOutputBuffer != 0, "lpOutputBuffer != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 834);                             // :834
        CGS_ASSERT_AT(lpPotentialContactsInterface != 0, "lpPotentialContactsInterface != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 835); // :835
        CGS_ASSERT_AT(lpSimModuleOutputBuffer != 0, "lpSimModuleOutputBuffer != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 836);           // :836

        // The output buffer's contact-spy interface must be empty (or unbound) before we
        // repopulate it (ContactSpyInterface::IsEmpty inlined at 0x825B04EC..0x825B0514).
        CGS_ASSERT_AT(lpOutputBuffer->GetContactSpyInterface()->IsEmpty(), "lpOutputBuffer->GetContactSpyInterface()->IsEmpty()", KAC_BRIDGE_FUNCTIONS_FILE, 838);                           // :838

        // Resolve all raw contact spies into the typed contact queues (const spy-queue accessor
        // @0x8259F078).
        ProcessContactSpies(lpSimModuleOutputBuffer->GetContactSpyQueue(),
                            lpPotentialContactsInterface,
                            lpPropRaceCarContactBuffer,
                            lvfTimeStep);

        for (s32 liEvent = 0; liEvent < mVehicleManager.GetDiscardedContacts()->GetLength(); ++liEvent)
        {
            mContactData.AddContact(mVehicleManager.GetDiscardedContacts()->GetEvent(liEvent));
        }

        // Publish: bind the output buffer's contact-spy interface to mContactData
        // (SetData carries the "lpData != NULL" tripwire, BrnContactSpyInterface.h:264).
        lpOutputBuffer->GetContactSpyInterface()->SetData(&mContactData);
    }

    // =================================================================================================
    // BrnPhysics::PhysicsModule::BridgeContactsToSimulation  @0x825A99E8   (TU lines :49..:463)
    //
    // The producer bridge of PhysicsModule::Update: turn this frame's potential contacts into
    // simulation add-contact events, then drain the five typed custom queues into the deformation
    // sensors. Reconstructed from the BURNOUT_X360_ARTIST.XEX asm with the PS3 DecFIGS out-of-line
    // build @0x6999C0 as the structural oracle (it keeps every accessor the X360 inlines
    // out-of-line, with the debug parameter names used below).
    //
    //   1) merged external contacts (GetLength(): mpQueue + custom queue [0]): entity-pair
    //      tripwires (:91..:103, :139/:140), InAddPotentialContact build (muTag = event index;
    //      frictions 0.4/0.5/0.5; WORLD ids -> mWorldRigidBodyId, deformation-local owners
    //      {6,7,9,10} keep the full packed id, every other owner keeps only its entity word),
    //      the PROP gate (owner 3 on either side: part/wheel frozen-flag lookup +
    //      PropManager::SetupAndValidatePropContact, false == drop), the per-material friction
    //      overrides ({9,10} -> 0.8/0.8/0.2, {6,7} -> 0.4/0.6/0.05), the IsValid tripwires
    //      (:274..:278), CheckContactQueueSize, then AddEventSafe into the sim queue.
    //   2) custom queue [6] (vehicle-world): normalize the COPY's mNormal in place, then
    //      ReadPotentialVehicleWorldContact with ContactId (i | 0x6000000).
    //   3) custom queue [9] (traffic-world): owner tripwires :334/:335, the
    //      VehicleManager::ValidateTrafficContact gate, then normalize + Read... (i | 0x9000000).
    //   4) the two simple-traffic bridges (world then car).
    //   5) custom queue [7] (racecar-racecar): unit-length tripwire (:384), ReadPotentialContact
    //      (i | 0x7000000).
    //   6) custom queue [13] (traffic-traffic): owner tripwires :410/:411, the
    //      PhysicalTrafficManager::ValidateAndFixUpTrafficTrafficContact gate (global->physical
    //      rewrite inside), unit-length tripwire (:422), ReadPotentialContact (i | 0xD000000).
    //   7) custom queue [8] (racecar-traffic): owner tripwires :447/:448, the traffic B id
    //      rewritten global->physical (GetPhysicsEntityIDFromGlobalEntityID + the high-dword
    //      splice, `sldi 32 ; clrldi 32 ; or` @0x825AB0F0), unit-length tripwire (:463),
    //      ReadPotentialContact (i | 0x8000000).
    //   8) DeformationManager::BridgeBodyPartCarContactsToSimulation +
    //      BridgeDetachedWheelCarContactsToSimulation, then ValidateSimulationContacts.
    //
    // The per-queue ContactId owner byte EQUALS the walked queue's index everywhere ([6]/[7]/
    // [8]/[9]/[13]) -- five independent confirmations of the accessor/index binding.
    // =================================================================================================
    void PhysicsModule::BridgeContactsToSimulation(
        CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimModuleInputBuffer,
        const PhysicsModuleIO::InputBuffer* lpInputBuffer,
        PhysicsModuleIO::PotentialContactInterface* lpContactInterface,
        Props::PropRaceCarContactBuffer* lpPropRaceCarContactBuffer )
    {
        CGS_ASSERT_AT(lpSimModuleInputBuffer != 0, "lpSimModuleInputBuffer != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 49);
        CGS_ASSERT_AT(lpInputBuffer != 0, "lpInputBuffer != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 50);

        f32 lfSimTimerTimeStep = lpSimModuleInputBuffer->GetTimeStep();

        const CgsSceneManager::SceneManagerIO::TriangleCacheInterface* lpTriCacheInterface =
            lpInputBuffer->GetVehicleInputInterface()->GetTriangleCacheInterface();

        PotentialContact lContact;
        CgsSceneManager::VolumeInstanceId lVolumeInstanceIDA;
        CgsSceneManager::VolumeInstanceId lVolumeInstanceIDB;
        s32 liNumEvents;

        liNumEvents = lpContactInterface->GetLength();

        s32 liI;

        mVehicleManager.ResetNonPhysicalContacts();

        for (liI = 0; liI < liNumEvents; ++liI)
        {
            InAddPotentialContact lAddContactEvent;
            ContactId lContactId;

            lContact = lpContactInterface->GetEvent(liI);
            lContactId.Set(PhysicsModuleIO::E_QUEUE_TYPE_EXTERNAL_FROM_SCENE_CONTACTS, liI, 0);

            lVolumeInstanceIDA = lContact.muVolumeInstanceIdA;
            lVolumeInstanceIDB = lContact.muVolumeInstanceIdB;

            CGS_ASSERT_AT(!(lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR && lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR), "!(lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR && lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR)", KAC_BRIDGE_FUNCTIONS_FILE, 91);
            CGS_ASSERT_AT(!(lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_WORLD && lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE), "!(lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_WORLD && lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)", KAC_BRIDGE_FUNCTIONS_FILE, 94);
            CGS_ASSERT_AT(!(lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE && lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_WORLD), "!(lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE && lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_WORLD)", KAC_BRIDGE_FUNCTIONS_FILE, 97);
            CGS_ASSERT_AT(!(lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR && lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE), "!(lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR && lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)", KAC_BRIDGE_FUNCTIONS_FILE, 100);
            CGS_ASSERT_AT(!(lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE && lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE), "!(lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE && lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)", KAC_BRIDGE_FUNCTIONS_FILE, 103);

            lAddContactEvent.muTag = lContactId;

            CGS_ASSERT_AT(lVolumeInstanceIDA.GetEntityIDOwner() != BrnWorld::E_ENTITYTYPE_RACECAR_WHEEL, "lVolumeInstanceIDA.GetEntityIDOwner() != BrnWorld::E_ENTITYTYPE_RACECAR_WHEEL", KAC_BRIDGE_FUNCTIONS_FILE, 139);
            CGS_ASSERT_AT(lVolumeInstanceIDB.GetEntityIDOwner() != BrnWorld::E_ENTITYTYPE_RACECAR_WHEEL, "lVolumeInstanceIDB.GetEntityIDOwner() != BrnWorld::E_ENTITYTYPE_RACECAR_WHEEL", KAC_BRIDGE_FUNCTIONS_FILE, 140);

            lAddContactEvent.mStaticFriction  = 0.5f;
            lAddContactEvent.mDynamicFriction = 0.4f;
            lAddContactEvent.mRestitution     = 0.5f;

            if (lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_WORLD)
            {
                lAddContactEvent.mIDA = mWorldRigidBodyId;
            }
            else if (lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR_DEFORMABLE_PART || lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_DEFORMABLE_PART || lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_DETACHED_RACECAR_WHEEL || lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_DETACHED_TRAFFIC_WHEEL)
            {
                lAddContactEvent.mIDA = lVolumeInstanceIDA.muId;
            }
            else
            {
                lAddContactEvent.mIDA = static_cast<u64>(static_cast<u32>(lVolumeInstanceIDA.GetEntityId())) << 32;
            }

            if (lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_WORLD)
            {
                lAddContactEvent.mIDB = mWorldRigidBodyId;
            }
            else if (lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR_DEFORMABLE_PART || lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_DEFORMABLE_PART || lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_DETACHED_RACECAR_WHEEL || lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_DETACHED_TRAFFIC_WHEEL)
            {
                lAddContactEvent.mIDB = lVolumeInstanceIDB.muId;
            }
            else
            {
                lAddContactEvent.mIDB = static_cast<u64>(static_cast<u32>(lVolumeInstanceIDB.GetEntityId())) << 32;
            }

            lAddContactEvent.mNormal   = lContact.mNormal;
            lAddContactEvent.mPointOnA = lContact.mPointOnA;
            lAddContactEvent.mPointOnB = lContact.mPointOnB;

            if (lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_PROP || lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_PROP)
            {
                bool lbOtherEntityIsFrozen = false;
                s32 liPoolIndex;

                if (lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR_DEFORMABLE_PART)
                {
                    liPoolIndex = static_cast<s32>(lAddContactEvent.mIDA & 0xFFFFu);

                    if (mDeformationManager.GetDetachedPartManager().IsPartIndexUsed(liPoolIndex))
                    {
                        lbOtherEntityIsFrozen = mDeformationManager.GetDetachedPartManager().GetPartFromIndex(static_cast<u16>(liPoolIndex))->IsFrozen();
                    }
                }
                else if (lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR_DEFORMABLE_PART)
                {
                    liPoolIndex = static_cast<s32>(lAddContactEvent.mIDB & 0xFFFFu);

                    if (mDeformationManager.GetDetachedPartManager().IsPartIndexUsed(liPoolIndex))
                    {
                        lbOtherEntityIsFrozen = mDeformationManager.GetDetachedPartManager().GetPartFromIndex(static_cast<u16>(liPoolIndex))->IsFrozen();
                    }
                }

                if (lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_DETACHED_RACECAR_WHEEL)
                {
                    liPoolIndex = static_cast<s32>(lAddContactEvent.mIDA & 0xFFFFu);

                    if (mDeformationManager.GetDetachedWheelManager().IsSlotUsed(static_cast<u16>(liPoolIndex)))
                    {
                        lbOtherEntityIsFrozen = mDeformationManager.GetDetachedWheelManager().GetWheel(static_cast<u16>(liPoolIndex))->IsFrozen();
                    }
                }
                else if (lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_DETACHED_RACECAR_WHEEL)
                {
                    liPoolIndex = static_cast<s32>(lAddContactEvent.mIDB & 0xFFFFu);

                    if (mDeformationManager.GetDetachedWheelManager().IsSlotUsed(static_cast<u16>(liPoolIndex)))
                    {
                        lbOtherEntityIsFrozen = mDeformationManager.GetDetachedWheelManager().GetWheel(static_cast<u16>(liPoolIndex))->IsFrozen();
                    }
                }

                if (!mPropManager.SetupAndValidatePropContact(
                        &lAddContactEvent,
                        &lContact,
                        &mVehicleManager,
                        lpSimModuleInputBuffer,
                        lpPropRaceCarContactBuffer,
                        mWorldRigidBodyId,
                        lbOtherEntityIsFrozen,
                        lfSimTimerTimeStep))
                {
                    continue;
                }
            }

            if (lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_DETACHED_RACECAR_WHEEL || lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_DETACHED_TRAFFIC_WHEEL || lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_DETACHED_RACECAR_WHEEL || lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_DETACHED_TRAFFIC_WHEEL)
            {
                lAddContactEvent.mDynamicFriction = 0.8f;
                lAddContactEvent.mStaticFriction  = 0.8f;
                lAddContactEvent.mRestitution     = 0.2f;
            }

            if (lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR_DEFORMABLE_PART || lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR_DEFORMABLE_PART || lVolumeInstanceIDB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_DEFORMABLE_PART || lVolumeInstanceIDA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_DEFORMABLE_PART)
            {
                lAddContactEvent.mDynamicFriction = 0.4f;
                lAddContactEvent.mStaticFriction  = 0.6f;
                lAddContactEvent.mRestitution     = 0.05f;
            }

            CGS_ASSERT_AT(rw::math::vpu::IsValid(rw::math::vpu::VecFloat(lAddContactEvent.mDynamicFriction)), "rw::math::IsValid( lAddContactEvent.mDynamicFriction)", KAC_BRIDGE_FUNCTIONS_FILE, 274);
            CGS_ASSERT_AT(rw::math::vpu::IsValid(rw::math::vpu::VecFloat(lAddContactEvent.mStaticFriction)), "rw::math::IsValid( lAddContactEvent.mStaticFriction )", KAC_BRIDGE_FUNCTIONS_FILE, 275);
            CGS_ASSERT_AT(rw::math::vpu::IsValid(lAddContactEvent.mNormal), "rw::math::IsValid( lAddContactEvent.mNormal)", KAC_BRIDGE_FUNCTIONS_FILE, 276);
            CGS_ASSERT_AT(rw::math::vpu::IsValid(lAddContactEvent.mPointOnA), "rw::math::IsValid( lAddContactEvent.mPointOnA)", KAC_BRIDGE_FUNCTIONS_FILE, 277);
            CGS_ASSERT_AT(rw::math::vpu::IsValid(lAddContactEvent.mPointOnB), "rw::math::IsValid( lAddContactEvent.mPointOnB)", KAC_BRIDGE_FUNCTIONS_FILE, 278);

            CheckContactQueueSize(lpSimModuleInputBuffer->GetAddContactQueue());
            lpSimModuleInputBuffer->GetAddContactQueue()->AddEventSafe(lAddContactEvent);
        }

        {
            s32 liEvent;
            const PhysicsModuleIO::PotentialContactInterface::CustomPotentialContactQueue* lpRaceCarWorldContacts = &lpContactInterface->GetRaceCarWithWorldQueueValidated();

            for (liEvent = 0; liEvent < lpRaceCarWorldContacts->GetLength(); ++liEvent)
            {
                ContactId lContactId;

                lContact = lpRaceCarWorldContacts->GetEvent(liEvent);
                lContact.mNormal = rw::math::vpu::Normalize(lContact.mNormal);

                lContactId.Set(PhysicsModuleIO::E_QUEUE_TYPE_RACECAR_WITH_WORLD_VALIDATED, liEvent, 0);

                mDeformationManager.ReadPotentialVehicleWorldContact(lContact, lContactId, lpSimModuleInputBuffer);
            }
        }

        {
            s32 liEvent;
            const PhysicsModuleIO::PotentialContactInterface::CustomPotentialContactQueue* lpTrafficWorldContacts = &lpContactInterface->GetTrafficWithWorldQueue();

            for (liEvent = 0; liEvent < lpTrafficWorldContacts->GetLength(); ++liEvent)
            {
                ContactId lContactId;

                lContact = lpTrafficWorldContacts->GetEvent(liEvent);

                CGS_ASSERT_AT(lContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE, "lContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", KAC_BRIDGE_FUNCTIONS_FILE, 334);
                CGS_ASSERT_AT(lContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_WORLD, "lContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_WORLD", KAC_BRIDGE_FUNCTIONS_FILE, 335);

                lContactId.Set(PhysicsModuleIO::E_QUEUE_TYPE_TRAFFIC_WITH_WORLD, liEvent, 0);

                if (mVehicleManager.ValidateTrafficContact(&lContact, lpTriCacheInterface, lfSimTimerTimeStep))
                {
                    lContact.mNormal = rw::math::vpu::Normalize(lContact.mNormal);

                    mDeformationManager.ReadPotentialVehicleWorldContact(lContact, lContactId, lpSimModuleInputBuffer);
                }
            }
        }

        BridgeSimpleTrafficWithWorldContactsToSimulation(lpSimModuleInputBuffer->GetAddContactQueue(), lpContactInterface);

        mVehicleManager.BridgeSimpleTrafficWithCarContactsToSimulation(lpSimModuleInputBuffer->GetAddContactQueue(), lpContactInterface);

        {
            s32 liEvent;
            const PhysicsModuleIO::PotentialContactInterface::CustomPotentialContactQueue* lpRaceCarRaceCarContacts = &static_cast<const PhysicsModuleIO::PotentialContactInterface*>(lpContactInterface)->GetRaceCarWithRaceCarQueue();

            for (liEvent = 0; liEvent < lpRaceCarRaceCarContacts->GetLength(); ++liEvent)
            {
                ContactId lContactId;

                lContact = lpRaceCarRaceCarContacts->GetEvent(liEvent);

                lContactId.Set(PhysicsModuleIO::E_QUEUE_TYPE_RACECAR_WITH_RACECAR, liEvent, 0);

                CGS_ASSERT_STREAM_AT(rw::math::vpu::IsZero(rw::math::vpu::Magnitude(lContact.mNormal) - rw::math::vpu::GetVecFloat_One(), rw::math::vpu::VecFloat(0.01f /* 0x82002138 */)),
                    "Un-normalised race car-race car contact: " << lContact.mNormal << "\n" << static_cast<u32>(lContact.muVolumeInstanceIdA.GetEntityId()) << "\n" << static_cast<u32>(lContact.muVolumeInstanceIdB.GetEntityId()) << "\n", KAC_BRIDGE_FUNCTIONS_FILE, 384);

                mDeformationManager.ReadPotentialContact(lContact, lContactId, lpSimModuleInputBuffer);
            }
        }

        {
            s32 liEvent;
            const PhysicsModuleIO::PotentialContactInterface::CustomPotentialContactQueue* lpTrafficTrafficContacts = &lpContactInterface->GetTrafficWithTrafficQueue();

            for (liEvent = 0; liEvent < lpTrafficTrafficContacts->GetLength(); ++liEvent)
            {
                ContactId lContactId;
                PotentialContact lTrafficTrafficContact;

                lTrafficTrafficContact = lpTrafficTrafficContacts->GetEvent(liEvent);

                CGS_ASSERT_AT(lTrafficTrafficContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE, "lTrafficTrafficContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", KAC_BRIDGE_FUNCTIONS_FILE, 410);
                CGS_ASSERT_AT(lTrafficTrafficContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE, "lTrafficTrafficContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", KAC_BRIDGE_FUNCTIONS_FILE, 411);

                if (mVehicleManager.GetPhysicalTrafficManager().ValidateAndFixUpTrafficTrafficContact(&lTrafficTrafficContact))
                {
                    lContactId.Set(PhysicsModuleIO::E_QUEUE_TYPE_TRAFFIC_WITH_TRAFFIC, liEvent, 0);

                    CGS_ASSERT_STREAM_AT(rw::math::vpu::IsZero(rw::math::vpu::Magnitude(lTrafficTrafficContact.mNormal) - rw::math::vpu::GetVecFloat_One(), rw::math::vpu::VecFloat(0.01f /* 0x82002138 */)),
                        "Un-normalised trafficr-traffic car contact: " << lTrafficTrafficContact.mNormal << "\n", KAC_BRIDGE_FUNCTIONS_FILE, 422);

                    mDeformationManager.ReadPotentialContact(lTrafficTrafficContact, lContactId, lpSimModuleInputBuffer);
                }
            }
        }

        {
            s32 liEvent;
            const PhysicsModuleIO::PotentialContactInterface::CustomPotentialContactQueue* lpRaceCarTrafficContacts = &static_cast<const PhysicsModuleIO::PotentialContactInterface*>(lpContactInterface)->GetRaceCarWithTrafficQueue();

            for (liEvent = 0; liEvent < lpRaceCarTrafficContacts->GetLength(); ++liEvent)
            {
                ContactId lContactId;
                PotentialContact lRaceCarTrafficContact;

                lRaceCarTrafficContact = lpRaceCarTrafficContacts->GetEvent(liEvent);

                CGS_ASSERT_AT(lRaceCarTrafficContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR, "lRaceCarTrafficContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_RACECAR", KAC_BRIDGE_FUNCTIONS_FILE, 447);
                CGS_ASSERT_AT(lRaceCarTrafficContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE, "lRaceCarTrafficContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", KAC_BRIDGE_FUNCTIONS_FILE, 448);

                CgsSceneManager::EntityId lTrafficGlobalId;
                CgsSceneManager::EntityId lTrafficPhysicsId;

                lTrafficGlobalId = lRaceCarTrafficContact.muVolumeInstanceIdB.GetEntityId();
                lTrafficPhysicsId = mVehicleManager.GetPhysicsEntityIDFromGlobalEntityID(lTrafficGlobalId);
                lRaceCarTrafficContact.muVolumeInstanceIdB.SetEntityId(lTrafficPhysicsId);

                lContactId.Set(PhysicsModuleIO::E_QUEUE_TYPE_RACECAR_WITH_TRAFFIC, liEvent, 0);

                CGS_ASSERT_STREAM_AT(rw::math::vpu::IsZero(rw::math::vpu::Magnitude(lRaceCarTrafficContact.mNormal) - rw::math::vpu::GetVecFloat_One(), rw::math::vpu::VecFloat(0.01f /* 0x82002138 */)),
                    "Un-normalised race car-traffic car contact: " << lRaceCarTrafficContact.mNormal << "\n" << static_cast<u32>(lRaceCarTrafficContact.muVolumeInstanceIdA.GetEntityId()) << "\n" << static_cast<u32>(lRaceCarTrafficContact.muVolumeInstanceIdB.GetEntityId()) << "\n", KAC_BRIDGE_FUNCTIONS_FILE, 463);

                mDeformationManager.ReadPotentialContact(lRaceCarTrafficContact, lContactId, lpSimModuleInputBuffer);
            }
        }

        mDeformationManager.BridgeBodyPartCarContactsToSimulation(lpSimModuleInputBuffer, lpInputBuffer, lpContactInterface);
        mDeformationManager.BridgeDetachedWheelCarContactsToSimulation(lpSimModuleInputBuffer, lpInputBuffer, lpContactInterface);

        ValidateSimulationContacts(lpSimModuleInputBuffer->GetAddContactQueue());
    }

    // =================================================================================================
    // BrnPhysics::PhysicsModule::BridgeSimpleTrafficWithWorldContactsToSimulation
    // (TU lines :500..:535)
    //
    // Leg (4a) of BridgeContactsToSimulation: turn every SIMPLE-traffic-vs-world potential contact
    // into a simulation add-contact event. Unlike the merged leg (1) this bridge has NO gate of any
    // kind -- no prop validation, no friction override, no IsValid tripwire, no drop path: every
    // queued contact becomes exactly one InAddPotentialContact.
    //
    //   * source queue: custom queue [10] == E_QUEUE_TYPE_SIMPLE_TRAFFIC_WITH_WORLD, and the
    //     ContactId owner byte the event carries is 0x0A -- the same queue-index == owner-byte
    //     binding the five loops of BridgeContactsToSimulation confirm.
    //   * owner tripwires: A is TRAFFIC_VEHICLE (:518), B is WORLD (:519). Fire-and-continue.
    //   * A side: the traffic vehicle's GLOBAL entity id is rewritten to its LOCAL PHYSICS id via
    //     VehicleManager::GetPhysicsEntityIDFromGlobalEntityID (the console inlines the whole
    //     helper here, all three arms -- the traffic map lookup, the race-car validation walk and the
    //     unsupported-type assert; its own asserts are the BrnPhysicalTrafficManager.h/
    //     BrnVehicleManager.h/CgsEntityId.h/CgsBitArray.h lines this body no longer repeats). An
    //     unmapped traffic vehicle yields K_INVALID_ENTITY_ID and the contact is STILL queued --
    //     the console has no drop arm here. Only the entity word rides into the rigid-body handle
    //     (`sldi 32`), the volume index is dropped.
    //   * B side: the world body handle, mWorldRigidBodyId, verbatim.
    //   * ⚠️ FRICTIONS ARE NOT THE MERGED LEG'S. The merged leg (1) seats static 0.5 / dynamic 0.4;
    //     this bridge seats static 0.4 / dynamic 0.5 off the SAME two float constants, with the two
    //     stores transposed. Carried as measured, not smoothed to the sibling.
    //   * the sim queue's headroom tripwire is this bridge's OWN (`GetLength() + 1 <
    //     GetMaxLength()`, :535) -- it does NOT call CheckContactQueueSize the way leg (1) does.
    // =================================================================================================
    void PhysicsModule::BridgeSimpleTrafficWithWorldContactsToSimulation(
        CgsPhysics::PhysicsSimulationIO::InputBuffer::InAddContactQueue* lpSimContactQueue,
        const PhysicsModuleIO::PotentialContactInterface* lpPotentialContactsInterface )
    {
        CGS_ASSERT_AT(lpSimContactQueue != 0, "lpSimContactQueue != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 500);
        CGS_ASSERT_AT(lpPotentialContactsInterface != 0, "lpPotentialContactsInterface != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 501);

        s32 liEvent;
        ContactId lContactId;
        PotentialContact lContact;

        const PhysicsModuleIO::PotentialContactInterface::CustomPotentialContactQueue* lpSimpleTrafficWorldContacts = &lpPotentialContactsInterface->GetSimpleTrafficWithWorldQueue();

        for (liEvent = 0; liEvent < lpSimpleTrafficWorldContacts->GetLength(); ++liEvent)
        {
            lContact = lpSimpleTrafficWorldContacts->GetEvent(liEvent);
            lContactId.Set(PhysicsModuleIO::E_QUEUE_TYPE_SIMPLE_TRAFFIC_WITH_WORLD, liEvent, 0);

            CGS_ASSERT_AT(lContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE, "lContact.muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", KAC_BRIDGE_FUNCTIONS_FILE, 518);
            CGS_ASSERT_AT(lContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_WORLD, "lContact.muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_WORLD", KAC_BRIDGE_FUNCTIONS_FILE, 519);

            InAddPotentialContact lAddContactEvent;

            CgsSceneManager::EntityId lTrafficGlobalId = lContact.muVolumeInstanceIdA.GetEntityId();

            lAddContactEvent.mPointOnA = lContact.mPointOnA;
            lAddContactEvent.mPointOnB = lContact.mPointOnB;
            lAddContactEvent.mNormal = lContact.mNormal;
            lAddContactEvent.mIDA = static_cast<u64>(static_cast<u32>(mVehicleManager.GetPhysicsEntityIDFromGlobalEntityID(lTrafficGlobalId))) << 32;
            lAddContactEvent.mIDB = mWorldRigidBodyId;
            lAddContactEvent.mStaticFriction = 0.4f;
            lAddContactEvent.mDynamicFriction = 0.5f;
            lAddContactEvent.mRestitution = 0.5f;
            lAddContactEvent.muTag = lContactId;

            CGS_ASSERT_AT(lpSimContactQueue->GetLength() + 1 < lpSimContactQueue->GetMaxLength(), "lpSimContactQueue->GetLength() + 1 < lpSimContactQueue->GetMaxLength()", KAC_BRIDGE_FUNCTIONS_FILE, 535);

            lpSimContactQueue->AddEventSafe(lAddContactEvent);
        }
    }

    // =================================================================================================
    // THE THREE REMAINING UPDATE BRIDGES -- landed 2026-08-09 (conductor wave), full bodies.
    // =================================================================================================

    // BrnPhysics::PhysicsModule::BridgeUpdatedVehiclesToSimulation @0x825ADEA8 (45 insns;
    // PS3 DecFIGS 0x691CFC, mangled signature authoritative). Console order kept 1:1:
    // construct a 60-slot InUpdateExternalBody queue on the stack, read (and DROP -- as
    // shipped, the result is dead in r3) the sim time step, push the module input's solver
    // iteration cap into the sim input, harvest the live vehicle bodies, append the queue.
    void PhysicsModule::BridgeUpdatedVehiclesToSimulation(
        CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimModuleInputBuffer,
        const PhysicsModuleIO::InputBuffer* lpInputBuffer )
    {
        CGS_ASSERT_AT(lpSimModuleInputBuffer != 0, "lpSimModuleInputBuffer != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 795);   // :795
        CGS_ASSERT_AT(lpInputBuffer != 0, "lpInputBuffer != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 796);                     // :796

        CgsModule::EventQueue<CgsPhysics::PhysicsSimulationIO::InUpdateExternalBody, 60>
            lUpdatedBodyQueue;
        lUpdatedBodyQueue.Construct();                            // @0x825A8370

        // As shipped: GetTimeStep's result is discarded (the call exists only for its
        // write-lock tripwire).
        (void)lpSimModuleInputBuffer->GetTimeStep();              // @0x8259ECD8

        lpSimModuleInputBuffer->SetMaxIterations(
            *lpInputBuffer->GetSolverMaxIterations() );   // @0x8259EDB0 / @0x8259FD38

        mVehicleManager.GetUpdatedVehicleBodies(&lUpdatedBodyQueue);        // @0x82619340

        lpSimModuleInputBuffer->AppendUpdateExternalBodyQueue<60>(&lUpdatedBodyQueue); // @0x825AC208
    }

    // BrnPhysics::PhysicsModule::BridgeVehicleManagerToSimulation_PostPhysics @0x825ADF60
    // (44 insns). Drain the vehicle manager's three simulation-request queues into the sim
    // input, in the console's order: removes first, then adds, then inertia changes.
    void PhysicsModule::BridgeVehicleManagerToSimulation_PostPhysics(
        CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimModuleInputBuffer,
        const Vehicle::VehicleManagerOutputBuffer* lpVehManagerOutputBuffer )
    {
        CGS_ASSERT_AT(lpSimModuleInputBuffer != 0, "lpSimModuleInputBuffer != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 993);   // :993
        CGS_ASSERT_AT(lpVehManagerOutputBuffer != 0, "lpVehManagerOutputBuffer != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 994); // :994

        lpSimModuleInputBuffer->AppendRemoveRigidBodyQueue<50>(lpVehManagerOutputBuffer->GetVehicleOutputRequestInterface()->GetRemovedRigidBodies());
        lpSimModuleInputBuffer->AppendAddRigidBodyQueue<50>(lpVehManagerOutputBuffer->GetVehicleOutputRequestInterface()->GetRequiredRigidBodies());
        lpSimModuleInputBuffer->AppendChangeRigidBodyInertiaQueue<200>(lpVehManagerOutputBuffer->GetVehicleOutputRequestInterface()->GetChangeRigidBodyInertiaQueue());
    }

    // =================================================================================================
    // BrnPhysics::PhysicsModule::BridgeVehicleManagerToSimulation_PostScene @0x825AB408 (52 insns)
    // THE SIM FIREWALL -- LANDED 2026-08-11 (prepare-chain wave); the boot gate it replaced is gone,
    // and this is its only definition tree-wide (LNK2005 is the tripwire if one ever comes back).
    //
    // THE GATE'S PRECONDITION IS SATISFIED, CHECKED RATHER THAN ASSUMED. The gate banner said
    // "DO NOT LAND THIS UNTIL THE TRACTION-LINE CHAIN IS CLOSED -- a body that enters the simulation
    // before the wheels can find the road falls forever." Both halves of that lifetime are now real
    // bodies in BrnVehicleManager_TractionLineTests.cpp: StartVehicleTractionLineTests @0x82629CE0
    // (allocations -> three Add legs -> RunTractionLineTestJobs) and EndVehicleTractionLineTests
    // @0x82633CD8 (WaitOn -> stream End -> ONE result cursor through the three harvests -> release),
    // landed by the 2026-08-11 lifetime wave. Read, not inferred, before writing this body.
    //
    // The console's four appends, in its own order, off the READ-locked request interface. The four
    // source offsets are the ones the gate banner cross-checked against BrnVehicleOutputInterface.h's
    // own queue seats, and each is reached BY NAME here:
    //     AppendRemoveRigidBodyQueue<50>(simIn, vehOut + 9616)   == mRemoveRigidBodyQueue
    //     AppendAddRigidBodyQueue   <50>(simIn, vehOut + 0)      == mRequiredRigidBodiesQueue
    //     AppendAddJointQueue       <10>(simIn, vehOut + 39904)  == mAddJointQueue
    //     AppendRemoveJointQueue    <10>(simIn, vehOut + 41840)  == mRemoveJointQueue
    //
    // =================================================================================================
    void PhysicsModule::BridgeVehicleManagerToSimulation_PostScene(
        CgsPhysics::PhysicsSimulationIO::InputBuffer* lpSimModuleInputBuffer,
        const Vehicle::VehicleManagerOutputBuffer* lpVehManagerOutputBuffer )
    {
        CGS_ASSERT_AT(lpSimModuleInputBuffer != 0, "lpSimModuleInputBuffer != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 870);       // :870
        CGS_ASSERT_AT(lpVehManagerOutputBuffer != 0, "lpVehManagerOutputBuffer != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 871);   // :871

        lpSimModuleInputBuffer->AppendRemoveRigidBodyQueue<50>(lpVehManagerOutputBuffer->GetVehicleOutputRequestInterface()->GetRemovedRigidBodies());
        lpSimModuleInputBuffer->AppendAddRigidBodyQueue<50>(lpVehManagerOutputBuffer->GetVehicleOutputRequestInterface()->GetRequiredRigidBodies());
        lpSimModuleInputBuffer->AppendAddJointQueue<10>(lpVehManagerOutputBuffer->GetVehicleOutputRequestInterface()->GetAddJointQueue());
        lpSimModuleInputBuffer->AppendRemoveJointQueue<10>(lpVehManagerOutputBuffer->GetVehicleOutputRequestInterface()->GetRemoveJointQueue());
    }

    // BrnPhysics::PhysicsModule::BridgeVehicleManagerToOutput (PS3 DecFIGS keeps it out of
    // line; the X360 inlines the whole body into Update @0x825B2408..0x825B2510, whose baked
    // asserts cite THIS file's :1025/:1026). Forward the request interface (VehicleOutputRequestInterface::Append -- five queue
    // appends, the inertia queue excluded); the caller holds the locks (0x825B23BC..0x825B2510).
    void PhysicsModule::BridgeVehicleManagerToOutput(
        PhysicsModuleIO::OutputBuffer* lpOutputBuffer,
        const Vehicle::VehicleManagerOutputBuffer* lpVehManagerOutputBuffer )
    {
        CGS_ASSERT_AT(lpOutputBuffer != 0, "lpOutputBuffer != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 1025);                   // :1025
        CGS_ASSERT_AT(lpVehManagerOutputBuffer != 0, "lpVehManagerOutputBuffer != NULL", KAC_BRIDGE_FUNCTIONS_FILE, 1026); // :1026

        lpOutputBuffer->GetVehicleOutputRequestInterface()->Append(
            lpVehManagerOutputBuffer->GetVehicleOutputRequestInterface());
    }
}
