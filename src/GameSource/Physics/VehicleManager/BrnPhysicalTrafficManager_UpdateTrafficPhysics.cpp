// ============================================================================
// BrnPhysicalTrafficManager_UpdateTrafficPhysics.cpp
//
//   BrnPhysics::Vehicle::PhysicalTrafficManager::UpdateTrafficPhysics @0x82644418 (259)
//
// The per-frame tick of every FULLY physical traffic body: install the driver's controls into
// the body, then run the full-physics update. Sole caller VehicleManager::UpdateVehiclePhysics.
//
// The address was an .ida-exports HOLE (absent from progress/identity.json); the body was dumped
// headless from a COPY of the ARTIST .i64. DWARF BrnPhysicalTrafficManager.h:152
//   void UpdateTrafficPhysics(float32_t, float32_t, const Matrix44Affine*, bool, bool)
// ============================================================================

// The used-vehicle walk's assert names CgsBitArray.h by its nested path in this unit (0x82644538).
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnSimpleVehiclePhysics.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnVehicleDriver.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverControls.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#define CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\vehiclemanager\\BrnPhysicalTrafficManager.h"
#define CGS_ARTIST_FILE_BRNPHYSICALTRAFFICVEHICLE_H "..\\..\\..\\GameSource\\Physics/VehicleManager/BrnPhysicalTrafficVehicle.h"

namespace BrnPhysics
{
namespace Vehicle
{
// @0x82644418, DWARF BrnPhysicalTrafficManager.h:152.
void PhysicalTrafficManager::UpdateTrafficPhysics(f32 lfSimTimeStep, f32 lfGameTimeStep,
                                                  const Matrix44Affine* lpCameraMatrix,
                                                  bool lbImpactTime, bool lbUnknownFalse)
{
    // PS3 cpp:1885..:1911. The controls handed to the vehicle are the driver's own, and traffic never uses the sixaxis
    // (`li r10, 0` 0x8264461C).
    for (s32 liUsedVehicle = mUsedTrafficVehicles.GetFirstNonZeroBit();
         liUsedVehicle >= 0;
         liUsedVehicle = mUsedTrafficVehicles.GetNextNonZeroBit(liUsedVehicle))
    {
        PhysicalTrafficVehicle* lpTrafficVehicle = GetTrafficVehicle(liUsedVehicle);

        if (lpTrafficVehicle->IsFullyPhysical())
        {
            TrafficPhysics* lpTrafficPhysics = lpTrafficVehicle->GetFullTrafficPhysics();
            VehicleDriver* lpDriver = GetTrafficDriver(liUsedVehicle);

            lpDriver->UpdateVehicle(lpTrafficPhysics);

            lpTrafficVehicle->Update(lfSimTimeStep, lfGameTimeStep, lpCameraMatrix, lpDriver->GetControls(),
                                     lbImpactTime, lbUnknownFalse, false);
        }
    }
}
}
}

#undef CGS_ARTIST_FILE_BRNPHYSICALTRAFFICVEHICLE_H
