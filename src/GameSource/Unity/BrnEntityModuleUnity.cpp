// BrnEntityModuleUnity: one of ARTIST's unity translation units (DWARF compile unit BrnEntityModuleUnity.cpp),
// ARTIST 0x822A4470-0x8230E490. Each member also compiles on its own; this file holds only their includes.
// Include form from ARTIST's __FILE__ strings (0x820164C0: ...gamesource\unity\../World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule.cpp).
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 126/139 transitions forward).
// File-local constants and helpers that two members both defined (anonymous-namespace or static names such as
// KF_MPH_TO_METRES_PER_SECOND, IsValid, KU_CGSID_NULL) carry a member suffix, since members that compiled
// as separate files now share one translation unit; the assert texts keep their original spelling.

#include "../World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule.cpp"
#include "../World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule_ModeArming.cpp"  // holds functions of BrnRaceCarEntityModule.cpp (x360 tree split)
#include "../World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule_Range.cpp"  // holds functions of BrnRaceCarEntityModule.cpp (x360 tree split)
#include "../World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule_ResetPump.cpp"  // holds functions of BrnRaceCarEntityModule.cpp (x360 tree split)
#include "../World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule_NearMissTailgate.cpp"  // holds functions of BrnRaceCarEntityModule.cpp (x360 tree split)
#include "../World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule_Render.cpp"  // holds functions of BrnRaceCarEntityModule.cpp (x360 tree split)
#include "../World/BrnPlaceOnTrackManager.cpp"  // unity member 1 (ARTIST ...RaceCarEntityModule/PlaceOnTrack/BrnPlaceOnTrackManager.cpp); the x360 tree keeps it under World/
#include "../World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModuleIO.cpp"
#include "../World/EntityModules/RaceCarEntityModule/BrnRaceCar.cpp"
#include "../World/EntityModules/RaceCarEntityModule/BrnActiveRaceCar.cpp"
#include "../World/EntityModules/RaceCarEntityModule/BrnRaceCarStreamer.cpp"
#include "../World/EntityModules/RaceCarEntityModule/BrnRaceCarBaseComponentStreamer.cpp"
#include "../World/EntityModules/RaceCarEntityModule/BrnRaceCarComponentStreamers.cpp"
#include "../World/EntityModules/RaceCarEntityModule/Boost/BrnBoostDebugComponent.cpp"
#include "../World/EntityModules/RaceCarEntityModule/Boost/BrnBoostManager.cpp"
#include "../World/EntityModules/RaceCarEntityModule/Boost/BrnBoostStrategy.cpp"
#include "../World/EntityModules/RaceCarEntityModule/Boost/BrnBoostBurnout2.cpp"
#include "../World/EntityModules/RaceCarEntityModule/Boost/BrnBoostBurnout3.cpp"
#include "../World/EntityModules/RaceCarEntityModule/Boost/BrnBoostBurnout5.cpp"
#include "../World/EntityModules/RaceCarEntityModule/PowerParking/BrnPowerParkingManager.cpp"
#include "../World/EntityModules/RaceCarEntityModule/NearMisses/BrnNearMissManager.cpp"
#include "../World/EntityModules/RaceCarEntityModule/AirTime/BrnAirTimeManager.cpp"
#include "../World/EntityModules/RaceCarEntityModule/TrafficCheck/BrnTrafficCheckManager.cpp"
#include "../World/EntityModules/RaceCarEntityModule/PowerParking/BrnPowerParkingDebugComponent.cpp"
#include "../World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModuleDebugComponent.cpp"
#include "../World/EntityModules/RaceCarEntityModule/CrashPlay/BrnCrashPlayManager.cpp"
#include "../World/EntityModules/RaceCarEntityModule/CrashPlay/BrnCrashPlayDebugComponent.cpp"
#include "../World/EntityModules/WorldEntityModule/BrnWorldEntityModule.cpp"
#include "../World/EntityModules/WorldEntityModule/Bridges/WorldEntityBridgePVSToOutput.cpp"
#include "../World/EntityModules/WorldEntityModule/PVSModule/BrnPVSModule.cpp"
#include "../World/EntityModules/WorldEntityModule/PVSModule/BrnPVSModuleIO.cpp"
#include "../World/DebugComponents/BrnCollisionDebugComponent.cpp"
#include "../World/Trigger/BrnTriggerEntityModule.cpp"  // unity member 28 (ARTIST ...TriggerEntityModule/BrnTriggerEntityModule.cpp); the x360 tree keeps it under World/Trigger/
#include "../World/EntityModules/TriggerEntityModule/BrnTriggerEntityModuleIO.cpp"
#include "../World/EntityModules/TriggerEntityModule/BrnTriggerEntityModuleDebugComponent.cpp"
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModule.cpp"
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModule_Streaming.cpp"  // holds functions of BrnPropEntityModule.cpp (x360 tree split)
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModule_Render.cpp"  // holds functions of BrnPropEntityModule.cpp (x360 tree split)
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModule_PreScene.cpp"  // holds functions of BrnPropEntityModule.cpp (x360 tree split)
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModuleIO_InputBuffer_PostScene.cpp"  // holds functions of brnpropentitymoduleio.cpp (x360 tree split)
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModuleIO_InputBuffer_Dispatch.cpp"  // holds functions of brnpropentitymoduleio.cpp (x360 tree split)
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModuleIO_InputBuffer_PreScene.cpp"  // holds functions of brnpropentitymoduleio.cpp (x360 tree split)
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModuleIO_OutputBuffer_PreScene.cpp"  // holds functions of brnpropentitymoduleio.cpp (x360 tree split)
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModuleIO_OutputBuffer_Prepare.cpp"  // holds functions of brnpropentitymoduleio.cpp (x360 tree split)
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModuleIO_OutputBuffer_PrePhysics.cpp"  // holds functions of brnpropentitymoduleio.cpp (x360 tree split)
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModuleIO_InputBuffer_PrePhysics.cpp"  // holds functions of brnpropentitymoduleio.cpp (x360 tree split)
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModuleIO_InputBuffer_PostPhysics.cpp"  // holds functions of brnpropentitymoduleio.cpp (x360 tree split)
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModuleIO_OutputBuffer_PostPhysics.cpp"  // holds functions of brnpropentitymoduleio.cpp (x360 tree split)
#include "../World/EntityModules/PropEntityModule/BrnPropEntityDebugComponent.cpp"
#include "../World/EntityModules/PropEntityModule/BrnPropEntityInstance.cpp"
#include "../World/EntityModules/PropEntityModule/BrnPropZoneManager.cpp"
#include "../World/EntityModules/PropEntityModule/BrnPropCellManager.cpp"
