// BrnTrafficUnity2: one of ARTIST's unity translation units (DWARF compile unit BrnTrafficUnity2.cpp),
// ARTIST 0x8274F690-0x8276429C. Each member also compiles on its own; this file holds only their includes.
// Include form from ARTIST's __FILE__ strings (...gamesource\unity\../World/EntityModules/
// TrafficEntityModule/BrnTrafficCarStreamer.cpp, ...gamesource\unity\../../SharedClasses/Traffic/...).
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 37/42 transitions forward); first member agrees with the PS3
// _GLOBAL__I_ first member. BrnTrafficJob, BrnTrafficLightCollection and BrnTrafficPvs have no
// pinned position (0-20 in the map): placed last, in the map's order.

// ARTIST's only CgsResourcePtr.h assert in this range (Logger::HashState 0x8275DFB8, the inlined
// ResourcePtr<TrafficData>::operator->) loads the GameShared-relative spelling (string 0x82007258); the unit
// reads the header with the relative selector, as BrnTrafficUnity's members do.
#define CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS
// ARTIST's constants of this unit do not hold the replay stream's "REPLAY " (KAC_STREAM_MAGIC_NUMBER; 0x820C0D24, 0x820C0D28), so the unit
// did not read that header. The switch is ours.
#define BRN_UNIT_WITHOUT_REPLAY_STREAM_HEADER
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficCarStreamer.cpp"
// PLACEHOLDER, not original code. ARTIST keeps KF_VEHICLE_BRAKING_FACTOR (or one of the two 2.0 behind it) in this unit at 0x820C0E00, so a
// function parsed here named it; no build shows which. This one only keeps the word in place and is never called.
namespace BrnTraffic { inline f32 PlaceholderReader_KF_VEHICLE_BRAKING_FACTOR() { return KF_VEHICLE_BRAKING_FACTOR; } }
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficDebugComponent.cpp"
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO.cpp"
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO_InputBuffer_Getters.cpp"  // holds functions of BrnTrafficEntityModuleIO.cpp (x360 tree split)
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficEntityModuleIO_InputBuffer_Dispatch.cpp"  // holds functions of BrnTrafficEntityModuleIO.cpp (x360 tree split)
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficFuzzyLogicBehaviours.cpp"
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficVehicleTypeRuntime_Prepare.cpp"  // holds functions of BrnTrafficVehicleTypeRuntime.cpp (x360 tree split)
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficHullRuntime.cpp"
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficLightManager.cpp"
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficLightRuntimeState.cpp"  // holds functions of BrnTrafficLightManager.cpp (x360 tree split)
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficLogger.cpp"
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficParam.cpp"
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficPatternGenerator.cpp"
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficPhysicsInfo.cpp"  // file name inferred: see the file
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficStaticParam.cpp"
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficTweakConstants.cpp"
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.cpp"
#include "../../SharedClasses/Traffic/BrnTrafficFlowType.cpp"
#include "../../SharedClasses/Traffic/BrnTrafficData.cpp"
#include "../../SharedClasses/Traffic/BrnTrafficDataResourceType.cpp"
// DWARF cpp homes without an assert (invisible to the unity map), world r26: FlowType::FixUp / FixDown (cpp:40 / :65),
// KillZone / KillZoneRegion::EndianSwap, VehicleAsset / VehicleTraits / VehicleType EndianSwap (empty on the console,
// no ARTIST symbol): TrafficData::FixUp / FixDown 0x827637D8 / 0x82763CB8 inline them and walk the tables.
#include "../../SharedClasses/Traffic/BrnTrafficKillZone.cpp"
#include "../../SharedClasses/Traffic/BrnTrafficVehicleAsset.cpp"
#include "../../SharedClasses/Traffic/BrnTrafficVehicleTraits.cpp"
#include "../../SharedClasses/Traffic/BrnTrafficVehicleType.cpp"
#include "../../SharedClasses/Traffic/BrnTrafficFuzzyEnvelopeSet.cpp"
#include "../../SharedClasses/Traffic/BrnTrafficGraphicsStubResourceType.cpp"
#include "../../SharedClasses/Traffic/BrnTrafficHull.cpp"   // unity member 16 (ARTIST ...SharedClasses/Traffic/BrnTrafficHull.cpp)
// Members the unity map cannot see (they hold no assert, so ARTIST bakes no __FILE__ for them) but DWARF names as
// the .cpp homes of the endian shims Hull::FixUp / FixDown walk (references/DecFIGS/dwarfdump/SharedClasses/Traffic/
// BrnTrafficStaticTraffic.cpp, BrnTrafficLightTrigger.cpp, Junctions/BrnJunctionLogicBox.cpp): ARTIST has no
// standalone symbol for any of them, so the unit sees their (empty) bodies and Hull::FixUp compiles the walks away.
#include "../../SharedClasses/Traffic/BrnTrafficStaticTraffic.cpp"
#include "../../SharedClasses/Traffic/BrnTrafficLightTrigger.cpp"
#include "../../SharedClasses/Traffic/Junctions/BrnJunctionLogicBox.cpp"
#include "../../SharedClasses/Traffic/BrnTrafficSection.cpp"
#include "../Jobs/Traffic/BrnTrafficJob.cpp"
#include "../../SharedClasses/Traffic/Junctions/BrnTrafficLightCollection.cpp"
#include "../../SharedClasses/Traffic/BrnTrafficPvs.cpp"
