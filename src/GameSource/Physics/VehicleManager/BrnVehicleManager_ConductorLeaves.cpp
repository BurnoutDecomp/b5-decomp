// ============================================================================
// GameSource/Physics/VehicleManager/BrnVehicleManager_ConductorLeaves.cpp
//
// A small per-frame leaf of the real
// PhysicsModule::Update @0x825B0640, bodied off the X360 image (home
// BrnVehicleManager.cpp is still unmounted -- the established slice pattern;
// fold back when the home mounts).
// ============================================================================

#include "GameSource/Physics/VehicleManager/BrnVehicleManager.h"

namespace BrnPhysics
{
namespace Vehicle
{
    // DWARF :375, X360 @0x8284CB38. EMPTY AS SHIPPED -- the retail body is a single
    // `blr` (image word 0x4E800020 at 0x8284CB38, read 2026-08-09), ICF-folded with
    // BaseCollisionGenerator::Destruct; the Update call site's `bl` therefore appears to
    // target that symbol with r3 == &mVehicleManager and f1 == the timestep. The PS3
    // DecFIGS build keeps the (equally empty) function out of line under its own name.
    // Reconstructed as the empty member it is -- NOT a gate, NOT a deferral: there is no
    // console behaviour to defer.
    void VehicleManager::ProcessWheelContacts(
        f32 /*lfTimeStep*/,
        BrnPhysics::PhysicsModuleIO::PotentialContactInterface* /*lpContactInterface*/)
    {
        // Empty on purpose (as shipped).
    }
}
}
