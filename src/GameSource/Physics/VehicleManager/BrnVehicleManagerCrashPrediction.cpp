#include "GameSource/Physics/VehicleManager/BrnVehicleManager.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleInputInterface.h"          // VehicleInputInterface + GetTriangleCacheInterface
#include "GameSource/Physics/BrnPhysicsModuleIO_PotentialContactInterface.h"              // PotentialContactInterface + GetRaceCarWithWorldQueueValidated
#include "GameSource/Physics/PhysicsUtilities/BrnPotentialContactOrderer.h"               // PotentialContactOrderer (+ PotentialContact typedef)
#include "GameShared/GameClasses/SceneManager/SharedIO/CgsPotentialContact.h"             // CgsSceneManager::SceneManagerIO::PotentialContact (muVolumeInstanceIdA)

// BrnPhysics::Vehicle::VehicleManager::HandleCrashPredictionForRaceCarAndWorld  @0x82640C28.
//
// The race-car-vs-world crash-prediction driver (called by DoCrashPrediction). It walks the
// physics module's already-validated race-car-vs-world potential-contact queue and processes it in
// contiguous GROUPS -- a group is a run of contacts that share the same volume-A entity word (the
// high dword of muVolumeInstanceIdA, i.e. all the world contacts against ONE race car). For each
// group it orders the contained contacts by predicted impact time (PotentialContactOrderer, which
// also prunes contacts that sit behind an earlier kept contact's plane), then dispatches every
// surviving contact to HandleRaceCarWorldPotentialContact. The DWARF types the return as void; the
// Hex-Rays `int result` return is the leftover r3 of the last call and is dropped.
//
// Store-for-store notes:
//   * v8  = lpContactInterface + 983152  -> maCustomEventQueues[6] (byte-proven), exposed as
//           GetRaceCarWithWorldQueueValidated() (accessor NAME flagged; index 6 is asm-proven).
//   * i   = high dword of the current contact's muVolumeInstanceIdA (asm `ld 0x30; srdi 32; clrlwi`).
//   * v47 = 0 (orderer.miNumEntries) at start + after each group flush -> PotentialContactOrderer::Construct().
//   * The contact is passed BY VALUE to HandleRaceCarWorldPotentialContact (asm marshals the 80-byte
//     record across r4-r10 + a stack tail via memcpy); the by-value C++ parameter reproduces that copy.
//   * a4 + 128016 = &VehicleInputInterface::mTriangleCacheInterface -> GetTriangleCacheInterface().
//   * PredictCarWorldContactTime returns a VecFloat; the driver reads its first lane (asm `lfs 0(r11)`)
//     as the impact time fed to AddContact.

namespace BrnPhysics
{
namespace Vehicle
{
    void VehicleManager::HandleCrashPredictionForRaceCarAndWorld(
        f32 lfSimTimerTimeStep,
        BrnPhysics::PhysicsModuleIO::PotentialContactInterface* lpPotentialContactInterface,
        const VehicleInputInterface* lpInputInterface,
        BrnPhysics::Vehicle::VehicleOutputInterface* lpVehicleOutputInterface,   // fork retired 2026-09-02, see BrnVehicleManager.h
        BrnPhysics::Vehicle::VehicleOutputRequestInterface* lpRequestOutputInterface,
        VehicleManagerOutputInterface* lpVehicleManagerOutputInterface,
        BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface)
    {
        typedef CgsSceneManager::SceneManagerIO::PotentialContact PotentialContact;

        // v8 = lpPotentialContactInterface + 983152 -> the validated race-car-vs-world contact sub-queue.
        const PhysicsModuleIO::PotentialContactInterface::CustomPotentialContactQueue* lpRaceCarWorldContacts =   // :9569
            &lpPotentialContactInterface->GetRaceCarWithWorldQueueValidated();

        PotentialContactOrderer lOrderer;                                                                        // :9564
        lOrderer.Construct();

        if (lpRaceCarWorldContacts->GetLength() > 0)                                                             // :9572
        {
            // The contacts come grouped by car: order and dispatch each group when the car changes.
            CgsSceneManager::EntityId lLastCarId = lpRaceCarWorldContacts->GetEvent(0).muVolumeInstanceIdA.GetEntityId();   // :9576

            for (s32 liEvent = 0; liEvent < lpRaceCarWorldContacts->GetLength(); ++liEvent)                      // :9578
            {
                const PotentialContact& lContact = lpRaceCarWorldContacts->GetEvent(liEvent);                    // :9580

                if (lContact.muVolumeInstanceIdA.GetEntityId() != lLastCarId)                                    // :9581
                {
                    s32 liNumContacts = lOrderer.SortContacts();                                                 // :9584
                    for (s32 liContactLoop = 0; liContactLoop < liNumContacts; ++liContactLoop)                  // :9586
                    {
                        const PotentialContact* lpContact = lOrderer.GetContact(liContactLoop);                  // :9588
                        HandleRaceCarWorldPotentialContact(                                                      // :9599
                            *lpContact,
                            lpRequestOutputInterface,
                            lpVehicleOutputInterface,
                            lpVehicleManagerOutputInterface,
                            lpDeformationInterface,
                            lpInputInterface->GetTriangleCacheInterface(),
                            lfSimTimerTimeStep);
                    }

                    lLastCarId = lContact.muVolumeInstanceIdA.GetEntityId();
                    lOrderer.Construct();
                }

                lOrderer.AddContact(&lContact, PredictCarWorldContactTime(lContact).GetFloat());                 // :9608
            }

            s32 liNumContacts = lOrderer.SortContacts();                                                         // :9612
            for (s32 liContactLoop = 0; liContactLoop < liNumContacts; ++liContactLoop)                          // :9614
            {
                const PotentialContact* lpContact = lOrderer.GetContact(liContactLoop);                          // :9616
                HandleRaceCarWorldPotentialContact(                                                              // :9626
                    *lpContact,
                    lpRequestOutputInterface,
                    lpVehicleOutputInterface,
                    lpVehicleManagerOutputInterface,
                    lpDeformationInterface,
                    lpInputInterface->GetTriangleCacheInterface(),
                    lfSimTimerTimeStep);
            }
        }
    }
}
}
