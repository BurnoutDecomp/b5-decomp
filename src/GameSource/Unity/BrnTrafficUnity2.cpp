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
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficCarStreamer.cpp"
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
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficStaticParam.cpp"
#include "../World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.cpp"
#include "../../SharedClasses/Traffic/BrnTrafficData.cpp"
#include "../../SharedClasses/Traffic/BrnTrafficDataResourceType.cpp"
#include "../../SharedClasses/Traffic/BrnTrafficFuzzyEnvelopeSet.cpp"
#include "../../SharedClasses/Traffic/BrnTrafficGraphicsStubResourceType.cpp"
#include "../../SharedClasses/Traffic/BrnTrafficSection.cpp"
#include "../Jobs/Traffic/BrnTrafficJob.cpp"
#include "../../SharedClasses/Traffic/Junctions/BrnTrafficLightCollection.cpp"
#include "../../SharedClasses/Traffic/BrnTrafficPvs.cpp"
// Left out until its duplicates are resolved: SharedClasses/Traffic/BrnTrafficHull.cpp (member 16)
// repeats BrnTrafficData.cpp's TU-local Rebase / UnBase / Is16Aligned helpers where the original
// calls rw::RwPtrAddBasePtr (the partial source's BrnTrafficHull.cpp:46, rw/core/base/rwptr/ptrnative.h),
// which the tree does not have yet.
