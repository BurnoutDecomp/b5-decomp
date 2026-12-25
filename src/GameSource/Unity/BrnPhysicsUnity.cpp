// BrnPhysicsUnity: one of ARTIST's unity translation units (DWARF compile unit BrnPhysicsUnity.cpp),
// ARTIST 0x8259C1C0-0x825B257C.
// Each member also compiles on its own; this file holds only their includes.
// Include form from ARTIST's __FILE__ strings (0x8208CBE0: ...gamesource\unity\../Physics/BrnPhysicsModule.cpp).
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 20/25 transitions forward);
// first member: the one PS3's static constructor names (_GLOBAL__I_ of BrnPhysics::PhysicsModule::Construct).

// The paths two headers' asserts carry in this unit: ARTIST's BridgeContactsToSimulation loads 0x8208C644 (0x825AAB90) for the
// inlined EntityId::Set / SetOwner and 0x8208CAA8 (0x825AABB0) for VehicleManager::GetPhysicsEntityIDFromGlobalEntityID.
#define CGS_ARTIST_CGSENTITYID_H_FILE "..\\..\\..\\GameShared\\GameClasses\\SceneManager/CgsEntityId.h"
#define CGS_ARTIST_BRNVEHICLEMANAGER_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\VehicleManager/BrnVehicleManager.h"

#include "../Physics/BrnPhysicsModule.cpp"
#include "../Physics/BrnPhysicsModuleIO_InputBuffer_Accessors.cpp"  // holds functions of BrnPhysicsModule.cpp (x360 tree split)
#include "../Physics/BrnPhysicsModuleBridgeFunctions.cpp"
#include "../Physics/BrnPhysicsModuleIO_InputBuffer.cpp"  // holds functions of BrnPhysicsModuleIO.cpp (x360 tree split)
#include "../Physics/BrnPhysicsModuleIO_OutputBuffer.cpp"  // holds functions of BrnPhysicsModuleIO.cpp (x360 tree split)
#include "../Physics/BrnPhysicsModuleIO_PotentialContactInterface.cpp"  // holds functions of BrnPhysicsModuleIO.cpp (x360 tree split): DWARF homes PotentialContactInterface's members in BrnPhysicsModuleIO.h; ARTIST emits them at 0x825A03C8..0x825A06A0 / 0x825A96C8 / 0x825E72F0, inside this unit
#include "../Physics/BrnPhysicsModuleUpdateFunctions.cpp"
#include "../Physics/BrnPhysicsModuleGameActions.cpp"  // holds functions of BrnPhysicsModuleUpdateFunctions.cpp (x360 tree split)
#include "../Physics/PhysicsUtilities/ExternalPhysicsBody.cpp"
#include "../Physics/PhysicsUtilities/InterpedParam3.cpp"
#include "../Physics/PhysicsUtilities/Spring1D.cpp"
#include "../Physics/PhysicsUtilities/SuspensionSpring.cpp"  // holds functions of Spring1D.cpp (x360 tree split)
#include "../Physics/PhysicsUtilities/ExternallySimulatedBody.cpp"
#include "../Physics/ContactSpies/BrnContactSpyData.cpp"
