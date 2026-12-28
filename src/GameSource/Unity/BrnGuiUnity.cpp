// BrnGuiUnity: one of ARTIST's unity translation units (DWARF compile unit BrnGuiUnity.cpp),
// ARTIST 0x824EC850-0x8252A944. Each member also compiles on its own; this file holds only their includes.
// Include form: as ARTIST's other unity TUs' __FILE__ strings show (relative to this directory).
// Members 0..33 are the DWARF compile unit's definitions in this order. The duplicate invented file-scope
// constants that kept the members from compiling as one unit (KAC_ARTIST_ASSERT_FILE / _HEADER in four members) are
// named per member now. Member 34, Events/BrnGuiAudioEvent.cpp, is BrnGuiEventTypeDefs.cpp's own text in the x360 tree.
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 123/133 transitions forward); first member from GCC's _GLOBAL__I_BrnGui::GuiCustRendererDebugComponent::Construct (DecFIGS).

// ARTIST's inlined LockBuffersForIO / UnlockBuffersForIO in this unit's debug components load the relative spelling of
// CgsModuleUtils.h's path (0x8250DBC8 `..\..\..\GameShared\GameClasses\Module/CgsModuleUtils.h`).
#define CGS_ARTIST_CGSMODULEUTILS_FILE "..\\..\\..\\GameShared\\GameClasses\\Module/CgsModuleUtils.h"
#include "../Gui/CustomRenderer/BrnGuiCustRendererDebugComponent.cpp"
#include "../Gui/BrnGuiDebugComponent.cpp"
#include "../Gui/BrnGuiHudMessagesDebugComponent.cpp"
#include "../Gui/BrnGuiSatNavDebugComponent.cpp"
#include "../Gui/BrnGuiGuiCacheDebugComponent.cpp"
#include "../Gui/BrnGuiCache.cpp"
#include "../Gui/BrnGuiPerfmons.cpp"
#include "../Gui/BrnGuiProfile.cpp"
#include "../Gui/BrnGuiOptionsDataProfile.cpp"
#include "../Gui/BrnGuiModule.cpp"
#include "../Gui/BrnGuiKeyboardHost.cpp"  // holds functions of BrnGuiModule.cpp (x360 tree split)
#include "../Gui/BrnGuiViewModule.cpp"
#include "../Gui/BrnGuiMovieManager.cpp"
#include "../Gui/BrnGuiMovieAllocator.cpp"  // holds functions of BrnGuiMovieManager.cpp (x360 tree split)
#include "../Gui/BrnGuiFsmController.cpp"
#include "../Gui/Flow/BrnBaseFlow.cpp"
#include "../Gui/Flow/HUD/BrnHudFlow.cpp"
#include "../Gui/Flow/Screen/BrnScreenFlow.cpp"
#include "../Gui/Flow/Overlay/BrnOverlayFlow.cpp"
#include "../Gui/BrnGuiHudMessageDirector.cpp"
// WorldDataController precedes HudMessageAnalyzer: ARTIST's TriggerChallengeEndedMessage (0x82520078) holds
// GetFreeburnChallengeList inline (`lwz r26,0x4a8(r10)`) next to the standalone copy at 0x824F3AF8, and the XDK
// inlines the out-of-line member only when its body has already been seen in the unit.
#include "../Gui/BrnGuiWorldDataController.cpp"
#include "../Gui/BrnGuiHudMessageAnalyzer.cpp"
#include "../Gui/BrnGuiAlwaysAvailableComponentsManager.cpp"
#include "../Gui/BrnGuiOverlaysDirector.cpp"
#include "../Gui/BrnGuiBurnoutSkillsManager.cpp"
#include "../Gui/BrnGuiFreeburnChallengeManager.cpp"
#include "../Gui/SatNav/BrnGuiTracker.cpp"
#include "../Gui/SatNav/BrnMapIconManager.cpp"
#include "../Gui/View/BrnRoadSignIconManager.cpp"   // DWARF home Gui/SatNav/BrnRoadSignIconManager.cpp; the x360 tree keeps it under View/
#include "../Gui/PFX/BrnGuiPFXHooks.cpp"
#include "../Gui/SatNav/BrnEventIconManager.cpp"
#include "../Gui/BrnGuiKeyboard.cpp"
#include "../Gui/PFX/Resource/BrnGuiPFXHooksResource.cpp"
#include "../Gui/PFX/BrnGuiEffectsArbitrator.cpp"
#include "../Gui/PFX/BrnPfxHookBlender.cpp"
#include "../Gui/Events/BrnGuiEventRoadRuleUpcomingRoads.cpp"  // ARTIST 0x82504718..0x82504B78, right behind PFXHookNodeBlender::Initialise.
#include "../Gui/BrnGuiEventTypeDefs.cpp"
