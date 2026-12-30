// BrnNetworkUnity: one of ARTIST's unity translation units (DWARF compile unit BrnNetworkUnity.cpp),
// ARTIST 0x82581A48-0x8259B57C. Each member also compiles on its own; this file holds only their includes.
// Include form from ARTIST's __FILE__ strings (0x82087668: ...gamesource\unity\../Network/BrnNetworkModule.cpp).
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 57/66 transitions forward); first member from GCC's _GLOBAL__I_BrnNetwork::BrnNetworkModule::Construct (DecFIGS).

#include "../Network/BrnNetworkModule.cpp"
#include "../Network/BrnNetworkModuleIO.cpp"
#include "../Network/BrnNetworkManager.cpp"
#include "../Network/BrnNetworkPlayer.cpp"
#include "../Network/BrnNetworkServers.cpp"
#include "../Network/BrnServerInterfaceBase.cpp"
#include "../Network/Components/BrnServerInterfaceDownloadableConfig.cpp"
#include "../Network/Components/BrnServerInterfaceTelemetry.cpp"
#include "../Network/Components/BrnServerInterfaceCustomCommands.cpp"
#include "../Network/BrnNetworkGameParams.cpp"
#include "../Network/Parameters/BrnNetworkGameSearchParams.cpp"
#include "../Network/Parameters/BrnNetworkPlayerInfoData.cpp"
#include "../Network/Parameters/BrnNetworkPlayerParams.cpp"
#include "../Network/Parameters/BrnNetworkQuickJoinParams.cpp"
#include "../Network/BrnNetworkGameResults.cpp"
#include "../Network/Parameters/BrnNetworkRoadRulesData.cpp"
#include "../Network/Parameters/BrnNetworkUsersetParams.cpp"
// X360 only; placed by address (0x82584AE0 follows UsersetParams 0x82584AB0), and SetCalvalryBurningRouteBest 0x82591D00 expands its bodies.
#include "../Network/Parameters/BrnNetworkEventScoreData.cpp"
// The seven debug components (UNITY_MAP members 16-22): the XDK inlines their small members into
// the manager and server-interface bodies, as ARTIST does (BrnServerInterfaceBase::Prepare / Release
// expand ServerInterfaceDebugComponent::Prepare / Release).
#include "../Network/Debug Components/BrnNetworkLiveRevengeDebugComponent.cpp"
#include "../Network/Debug Components/BrnNetworkStatsDebugComponent.cpp"
#include "../Network/Debug Components/BrnNetworkBuddyManagerDebugComponent.cpp"
#include "../Network/Debug Components/BrnNetworkServerInterfaceDebugComponent.cpp"
#include "../Network/Debug Components/BrnNetworkScoreboardDebugComponent.cpp"
#include "../Network/Debug Components/BrnNetworkRoadRulesManagerDebugComponent.cpp"
#include "../Network/Debug Components/BrnNetworkImageManagerDebugComponent.cpp"
// X360 only; placed by address (0x82586530 follows ImageManager's GetName 0x82586520).
#include "../Network/Debug Components/BrnNetworkEventScoresManagerDebugComponent.cpp"
#include "../Network/BrnNetworkPlayerMenuData.cpp"
#include "../Network/Utilities/BrnNetworkRounder.cpp"
// The X360 camera is the last member: its PS3 sibling BrnNetworkCameraPS3.cpp ends with this TU's
// _GLOBAL__I_/_GLOBAL__D_ BrnNetwork::BrnNetworkModule::Construct (DecFIGS cpp:1249/1250), and ARTIST's
// camera bodies (0x825866B0..0x825977C0) lie inside the range above, under the unity __FILE__ path
// gamesource\unity\../Network/X360/BrnNetworkCameraX360.cpp.
#include "../Network/Managers/X360/BrnNetworkCameraX360.cpp"
