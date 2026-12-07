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
#include "../World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModuleIO_PreSceneAccessors.cpp"  // out-of-line header-inline accessors of BrnRaceCarEntityModuleIO.h (ARTIST 0x822B52C0, 0x822B5950 sit in this unit)
#include "../World/EntityModules/RaceCarEntityModule/BrnRaceCar.cpp"
#include "../World/EntityModules/RaceCarEntityModule/SharedIO/BrnRCEntityActiveRaceCarOutputInterface.cpp"  // x360 source of ARTIST functions the map homes in member 3 (BrnRaceCar.cpp, UNITY_MAP.md): the interface's header-inline COMDATs the unit emits between BrnRaceCarEntityModuleIO.cpp and BrnActiveRaceCar.cpp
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
#include "../World/EntityModules/WorldEntityModule/BrnWorldEntityModuleIO_OutputBuffer_Prepare.cpp"  // unity member 24 (ARTIST ...WorldEntityModule/BrnWorldEntityModuleIO.cpp, DWARF :27..:160 in this order: Prepare, InputPreScene, OutputPreScene, the four empty buffers, InputPostPhysics, OutputPostPhysics, GenerateDispatchLists); the x360 tree splits it over the next seven files
#include "../World/EntityModules/WorldEntityModule/BrnWorldEntityModuleIO_InputBuffer_PreScene.cpp"  // holds functions of BrnWorldEntityModuleIO.cpp (x360 tree split)
#include "../World/EntityModules/WorldEntityModule/BrnWorldEntityModuleIO_OutputBuffer_PreScene.cpp"  // holds functions of BrnWorldEntityModuleIO.cpp (x360 tree split)
#include "../World/EntityModules/WorldEntityModule/BrnWorldEntityModuleIO_EmptyBuffers.cpp"  // holds functions of BrnWorldEntityModuleIO.cpp (x360 tree split)
#include "../World/EntityModules/WorldEntityModule/BrnWorldEntityModuleIO_InputBuffer_PostPhysics.cpp"  // holds functions of BrnWorldEntityModuleIO.cpp (x360 tree split)
#include "../World/EntityModules/WorldEntityModule/BrnWorldEntityModuleIO_OutputBuffer_PostPhysics.cpp"  // holds functions of BrnWorldEntityModuleIO.cpp (x360 tree split)
#include "../World/EntityModules/WorldEntityModule/BrnWorldEntityModuleIO_InputBuffer_GenerateDispatchLists.cpp"  // holds functions of BrnWorldEntityModuleIO.cpp (x360 tree split)
#include "../World/EntityModules/WorldEntityModule/PVSModule/BrnPVSModule.cpp"
#include "../World/EntityModules/WorldEntityModule/PVSModule/BrnPVSModuleIO.cpp"
#include "../World/DebugComponents/BrnCollisionDebugComponent.cpp"
#include "../World/Trigger/BrnTriggerEntityModule.cpp"  // unity member 28 (ARTIST ...TriggerEntityModule/BrnTriggerEntityModule.cpp); the x360 tree keeps it under World/Trigger/
#include "../World/EntityModules/TriggerEntityModule/BrnTriggerEntityModuleIO.cpp"
#include "../World/EntityModules/TriggerEntityModule/BrnTriggerEntityModuleIO_Accessors.cpp"  // out-of-line header-inline accessors of BrnTriggerEntityModuleIO.h (ARTIST 0x822BCF38 sits in this unit)
#include "../World/EntityModules/TriggerEntityModule/BrnTriggerEntityModuleIO_QueueAccessors.cpp"  // same (ARTIST 0x822BCE90..0x822BD1D8)
#include "../World/EntityModules/TriggerEntityModule/BrnTriggerEntityModuleDebugComponent.cpp"
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModule.cpp"
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModule_Streaming.cpp"  // holds functions of BrnPropEntityModule.cpp (x360 tree split)
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModule_Render.cpp"  // holds functions of BrnPropEntityModule.cpp (x360 tree split)
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModule_PreScene.cpp"  // holds functions of BrnPropEntityModule.cpp (x360 tree split)
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModuleIO_InputBuffer_PostScene.cpp"  // holds functions of brnpropentitymoduleio.cpp (x360 tree split)
#include "../World/EntityModules/PropEntityModule/BrnPropEntityModuleIO_OutputBuffer_PostScene.cpp"  // holds functions of brnpropentitymoduleio.cpp (x360 tree split; DWARF :206 / :221, right after InputBuffer_PostScene :174 / :190)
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
// Header-inline members of the AI and race-car IO interfaces that ARTIST emits out of line inside this unit
// (AIRaceCarInterface 0x822B2DC0..0x822B3178, RCEntityGlobalRaceCarOutputInterface::SetRaceCarData 0x822B4138):
// the unit's BitArray accessors load the nested-include spelling (the define at the top of the first member), where
// the same interfaces' copies in the AI and game-state units load the plain one, so each file also compiles alone.
#include "../World/AI/SharedIO/BrnAIRaceCarInterface.cpp"
#include "../World/EntityModules/RaceCarEntityModule/SharedIO/BrnRCEntityGlobalRaceCarOutputInterface.cpp"
#include "../World/EntityModules/PropEntityModule/BrnPropCellManager.cpp"
