// BrnPhysicsUnity2: one of ARTIST's unity translation units (DWARF compile unit BrnPhysicsUnity2.cpp),
// ARTIST 0x825B5098-0x8264AD10. Each member also compiles on its own; this file holds only their includes and one placeholder.
// Include form from ARTIST's __FILE__ strings (0x82091150: ...gamesource\unity\../Physics/VehicleManager/BrnVehicleManager.cpp).
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 117/129 transitions forward);
// TrafficPhysics.cpp sits between BrnVehicleDriver.cpp and RaceCarPhysics.cpp: ARTIST's startup table registers the constants
// of Wheel.cpp (slots 0x82CD17F4..0x82CD1818) before that of BrnVehicleDriver.cpp (0x82CD181C,
// read by StartCatchupInterpolation), those of TrafficPhysics.cpp (0x82CD1820..0x82CD1838) and RaceCarPhysics.cpp (0x82CD183C..).
// The same table places BrnVehicleConstants.cpp first (0x82CD1538..0x82CD1540), BrnCollidableBody.cpp (0x82CD1894) before
// BrnDeformableObject.cpp, and BrnPhysicalWheel.cpp (0x82CD1984..0x82CD1990) and BrnAbsorptionTable.cpp (0x82CD1994..0x82CD199C)
// between BrnPhysicalBodyPart.cpp and BrnPropManager.cpp.
//
// Compiles as one TU since the members' file-local names stopped colliding (each member still compiles on its own):
// the per-file KAC_ARTIST_ASSERT_FILE constants, the duplicated anonymous-namespace constants and helpers of the
// BrnVehicleManager / BrnPhysicalTrafficManager / BrnDeformationManager split files, and BrnVehicleManager_CrashState's
// ImpactIoEventRecord (a second, int-typed copy of BrnVehicleManager.cpp's) carry a _<MEMBER> suffix in the file that
// repeated them; Engine.cpp writes (std::min) / (std::max) because an earlier member's <xtl.h> defines the macros (D11).
// Net effect against fresh standalone compiles of the members (unity/impl/bulkgain.py --fresh): 3 functions exact that
// no standalone copy is (PenetrationSolver's IOBufferStack Create/DestroyIOBuffer 0x825BC9E8 / 0x825BCAD8, VehicleManager::
// Release 0x82615FF8; 680 B). Four standalone-exact functions are not exact in the unity copy and stay exact in their own
// objects (BurnoutBodyPartID::Set, BurnoutWheelBodyID::Set, IKBodyPart::Update, StuntOffencesManager::Update).

// CgsEntityId.h's assert path in this unit is the `..` root spelling (string 0x8208C644): ARTIST's
// VehicleManager::BridgeSimpleTrafficWithCarContactsToSimulation 0x825C83B0 (and 17 more functions of this unit's range,
// among them DoRaceCarWorldContactGeneration 0x825EB140 and ProcessShowtimeShunts 0x82629F20) load it for the inlined
// EntityId::Set / SetOwner asserts (CgsEntityId.h:116/:117/:118), where the world unity's out-of-line copy 0x82277330
// loads the header's absolute default.
#define CGS_ARTIST_CGSENTITYID_H_FILE "..\\..\\..\\GameShared\\GameClasses\\SceneManager/CgsEntityId.h"

// CgsSceneManagerIO_SceneUpdate.h is the other way round: this unit's copies of its asserts load the absolute path
// (AddForCollision's :1070 at 0x8260AB2C in PhysicalBodyPart::AddToScene and at 0x8260C738), the entity unit's the `..` one.
#define KAC_SCENE_UPDATE_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsSceneManagerIO_SceneUpdate.h"

// This unit loads CgsResourcePtr.h by the relative include-directory spelling: ARTIST 0x825E5210
// (ResourcePtr<StreamedDeformationSpec>::GetMemoryResource, line 581) references 0x82007258.
#define CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS
#include "../Physics/VehicleManager/BrnVehicleConstants.cpp"
#include "../Physics/VehicleManager/BrnVehicleManager.cpp"
#include "../Physics/VehicleManager/BrnVehicleManagerPlayerStats.cpp"  // holds functions of BrnVehicleManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnVehicleManager_CrashState.cpp"  // holds functions of BrnVehicleManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnVehicleManager_TractionLineTests.cpp"  // holds functions of BrnVehicleManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnVehicleManager_ImpactHelpers.cpp"  // holds functions of BrnVehicleManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnVehicleManager_PlayerStuck.cpp"  // holds functions of BrnVehicleManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnVehicleManager_RaceCarTrafficContact.cpp"  // holds functions of BrnVehicleManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnVehicleManager_DriverArms.cpp"  // holds functions of BrnVehicleManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnPotentialContactAverager.cpp"  // holds functions of BrnVehicleManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnVehicleManager_WriteOutVehicleStats.cpp"  // holds functions of BrnVehicleManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnVehicleManager_ReadUpdatedBodies.cpp"  // holds functions of BrnVehicleManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnVehicleManager_PrepareData.cpp"  // holds functions of BrnVehicleManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnVehicleManager_ProcessCrashingNetworkCars.cpp"  // holds functions of BrnVehicleManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnVehicleManager_InstantTakedown.cpp"  // holds functions of BrnVehicleManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnVehicleManagerCrashPrediction.cpp"  // holds functions of BrnVehicleManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnVehicleManager_UpdateDrivers.cpp"  // holds functions of BrnVehicleManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnVehicleManager_DoCrashPrediction.cpp"  // holds functions of BrnVehicleManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnVehicleManagerContactGeneration.cpp"
#include "../Physics/VehicleManager/BrnVehicleManagerDebugComponent.cpp"
#include "../Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.cpp"
#include "../Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface_UpdateRaceCarState.cpp"  // holds functions of BrnVehicleOutputInterface.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnVehicleManagerIO.cpp"
#include "../Physics/VehicleManager/BrnPhysicalTrafficManagerDebugComponent.cpp"
#include "../Physics/VehicleManager/BrnPhysicalTrafficManager.cpp"
#include "../Physics/VehicleManager/BrnPhysicalTrafficManager_Prepare.cpp"  // holds functions of BrnPhysicalTrafficManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnPhysicalTrafficManager_Remove.cpp"  // holds functions of BrnPhysicalTrafficManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnPhysicalTrafficManager_TrafficEvents.cpp"  // holds functions of BrnPhysicalTrafficManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnPhysicalTrafficManager_CrashResponse.cpp"  // holds functions of BrnPhysicalTrafficManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnPhysicalTrafficManager_TractionLineTests.cpp"  // holds functions of BrnPhysicalTrafficManager.cpp (x360 tree split)
#include "../Physics/VehicleManager/BrnPhysicalTrafficManager_WriteOutVehicleStats.cpp"  // holds functions of BrnPhysicalTrafficManager.cpp (x360 tree split)
#include "../Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPartPool.cpp"
#include "../Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPartPool_Remove.cpp"  // holds functions of BrnPhysicalBodyPartPool.cpp (x360 tree split)
#include "../Physics/DeformationManager/DeformationPhysics/BrnVehicleRigidBody.cpp"
#include "../Physics/DeformationManager/DeformationPhysics/BrnDetachedPartManager.cpp"
#include "../Physics/VehicleManager/VehiclePhysics/Engine.cpp"
#include "../Physics/VehicleManager/VehiclePhysics/VehicleAttribs.cpp"
#include "../Physics/VehicleManager/VehiclePhysics/VehiclePhysics.cpp"
#include "../Physics/VehicleManager/VehiclePhysics/Wheel.cpp"
#include "../Physics/VehicleManager/VehiclePhysics/BrnVehicleDriver.cpp"
#include "../Physics/VehicleManager/VehiclePhysics/TrafficPhysics.cpp"
#include "../Physics/VehicleManager/VehiclePhysics/RaceCarPhysics.cpp"
#include "../Physics/VehicleManager/VehiclePhysics/BrnArticulatedJoint.cpp"
#include "../Physics/VehicleManager/VehiclePhysics/BrnArticulatedJointPool.cpp"
#include "../Physics/VehicleManager/VehiclePhysics/BrnSimpleVehiclePhysics.cpp"
#include "../Physics/VehicleManager/VehiclePhysics/B5PhysicsHandlingDebugComponent.cpp"
#include "../Physics/VehicleManager/VehiclePhysics/BrnGripCurveDebugWindow.cpp"  // holds functions of B5PhysicsHandlingDebugComponent.cpp (x360 tree split)
#include "../Physics/DeformationManager/BrnDeformationManager.cpp"
#include "../Physics/DeformationManager/BrnDeformationManager_Contacts.cpp"  // holds functions of BrnDeformationManager.cpp (x360 tree split)
#include "../Physics/DeformationManager/BrnDeformationManager_ContactFixups.cpp"  // holds functions of BrnDeformationManager.cpp (x360 tree split)
#include "../Physics/DeformationManager/BrnDeformationManager_Output.cpp"  // holds functions of BrnDeformationManager.cpp (x360 tree split)
#include "../Physics/DeformationManager/BrnDeformationDebugComponent.cpp"
#include "../Physics/DeformationManager/DeformationPhysics/BrnCollidableBody.cpp"
#include "../Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.cpp"
#include "../Physics/DeformationManager/DeformationPhysics/BrnDetachedWheelManager.cpp"
#include "../Physics/DeformationManager/DeformationPhysics/BrnDeformationSensor.cpp"
#include "../Physics/DeformationManager/DeformationPhysics/BrnImpulsePasser.cpp"
#include "../Physics/DeformationManager/DeformationPhysics/BrnIKBodyPart.cpp"

// PLACEHOLDER, not original code. From PhysicalBodyPart::LimitVelocities on (0x825BA774), ARTIST's functions of this unit read every
// 0.8 through KF_JOINT_ANGLE_BREAK_EXTENT (BrnArticulatedJointPool.h, 0x8208F9C8). The compiler does that only when a function
// compiled before them reads the constant; the linker then dropped that function, and no build shows it. This one only takes its
// place: it is never called and does not reach the image. The header's inline placeholder is never compiled, so it cannot do it.
namespace BrnPhysics { namespace Vehicle { f32 PlaceholderReader_KF_JOINT_ANGLE_BREAK_EXTENT_Compiled() { return KF_JOINT_ANGLE_BREAK_EXTENT; } } }
#include "../Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPart.cpp"
#include "../Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPart_Remove.cpp"  // holds functions of BrnPhysicalBodyPart.cpp (x360 tree split)
#include "../Physics/DeformationManager/DeformationPhysics/BrnPhysicalWheel.cpp"
#include "../Physics/DeformationManager/DeformationPhysics/BrnAbsorptionTable.cpp"
#include "../Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.cpp"
#include "../Physics/DeformationManager/DeformationPhysics/BrnSensorSpec.cpp"  // no function of it left in ARTIST: see the file
#include "../Physics/DeformationManager/DeformationPhysics/BrnPenetrationSolver.cpp"
#include "../Physics/PropManager/BrnPropManager.cpp"
#include "../Physics/PropManager/BrnPropDebugComponent.cpp"
#include "../Physics/VehicleManager/StuntOffences/BrnStuntOffencesManager.cpp"
