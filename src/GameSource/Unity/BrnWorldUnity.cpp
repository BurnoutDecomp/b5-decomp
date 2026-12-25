// BrnWorldUnity: one of ARTIST's unity translation units (DWARF compile unit BrnWorldUnity.cpp),
// ARTIST 0x827B06C8-0x827DB39C. Each member also compiles on its own; this file holds only their includes.
// Include form from ARTIST's __FILE__ strings (0x820CAA80: ...gamesource\unity\../World/BrnWorldModule.cpp).
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 41/50 transitions forward);

#include "../World/BrnWorldModule.cpp"
#include "../World/BrnWorldModuleIO.cpp"
#include "../World/BrnWorldModuleIO_UpdateOutputBuffer.cpp"  // holds functions of BrnWorldModuleIO.cpp (x360 tree split)
#include "../World/BrnWorldModuleIO_DispatchInputBuffer.cpp"  // holds functions of BrnWorldModuleIO.cpp (x360 tree split)
#include "../World/BrnBaseStreamer.cpp"
#include "../World/BrnWorldGraphicsStreamer.cpp"
#include "../World/EnvironmentManager/BrnEnvironmentManager.cpp"
#include "../World/EnvironmentManager/BrnGlobalIrradianceManager.cpp"
#include "../World/CrashModule/BrnCrashModule.cpp"
#include "../World/CrashModule/BrnCrashModule_TrafficCrashes.cpp"  // holds functions of BrnCrashModule.cpp (x360 tree split)
#include "../World/CrashModule/BrnRaceCarCrash.cpp"  // holds functions of BrnCrashModule.cpp (x360 tree split)
#include "../World/CrashModule/BrnTrafficCrash.cpp"  // holds functions of BrnCrashModule.cpp (DWARF-home path in its asserts; ARTIST 0x827B1608 TrafficCrash::Construct)
#include "../World/CrashModule/SharedIO/BrnCrashModuleIO_OutputBuffer_PreScene.cpp"   // BrnCrashModuleIO.cpp (UNITY_MAP member 7): the Constructs ARTIST inlines into the unity's IOBufferStack instances
#include "../World/CrashModule/SharedIO/BrnCrashModuleIO_OutputBuffer_PostPhysics.cpp"
#include "../World/CrashModule/SharedIO/BrnCrashModuleIO_InputBuffers.cpp"
#include "../World/DebugComponents/BrnWorldDebugComponent.cpp"
#include "../World/DebugComponents/BrnPVSDebugComponent.cpp"
#include "../World/DebugComponents/BrnSkyDebugComponent.cpp"
#include "../World/EnvironmentMap/BrnEnvironmentMap.cpp"
#include "../World/ShadowMap/BrnShadowMap.cpp"
#include "../World/BrnShaderLodInfo.cpp"  // DWARF home of ShaderLodInfo::Construct / Update (BrnShaderLodInfo.cpp:34 / :28); ARTIST inlines both into WorldModule (after the crash module: the unit's first 20.0f is KF_NETWORK_CRASH_TIMEOUT 0x820CA5A8, which every later 20.0f shares)
