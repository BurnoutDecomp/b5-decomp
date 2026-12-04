// BrnGuiCustomRendererUnity: one of ARTIST's unity translation units (DWARF compile unit BrnGuiCustomRendererUnity.cpp),
// ARTIST 0x82444040-0x8246AFEC. Each member also compiles on its own; this file holds only their includes.
// Include form: as ARTIST's other unity TUs' __FILE__ strings show (relative to this directory).
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 64/71 transitions forward); first member from GCC's _GLOBAL__I_BrnGui::CustomRendererManager::Construct (DecFIGS).

#include "../Gui/CustomRenderer/BrnCustomRenderer.cpp"
#include "../Gui/CustomRenderer/Renderers/BrnSatNavRenderer.cpp"
#include "../Gui/CustomRenderer/Renderers/BrnNetworkPlayerImageRenderer.cpp"
#include "../Gui/CustomRenderer/Renderers/BrnMainMapRenderer.cpp"
#include "../Gui/CustomRenderer/Renderers/BrnBoostBarRenderer.cpp"
#include "../Gui/CustomRenderer/Renderers/BrnAboveCarRenderer.cpp"
#include "../Gui/CustomRenderer/Renderers/BrnProgressBarRenderer.cpp"
#include "../Gui/CustomRenderer/Renderers/BrnBlackBarRenderer.cpp"
#include "../Gui/CustomRenderer/Renderers/BrnInGameMessageRenderer.cpp"
#include "../Gui/CustomRenderer/Renderers/BrnCrashNavIconRenderer.cpp"
#include "../Gui/CustomRenderer/Renderers/BrnRoadSign.cpp"  // holds functions of BrnCrashNavIconRenderer.cpp (x360 tree split)
#include "../Gui/CustomRenderer/Renderers/BrnCreditsTextRenderer.cpp"
#include "../Gui/BrnGuiColourCalibrationScreen.cpp"
#include "../Gui/SatNav/BrnSatNavComponent.cpp"  // holds functions of brnsatnav.cpp (x360 tree split)
#include "../../SharedClasses/Gui/SatNav/BrnMapUtils.cpp"
#include "../Gui/SatNav/BrnMainMap.cpp"
#include "../../SharedClasses/Gui/SatNav/BrnSatNavTile.cpp"
#include "../../SharedClasses/Gui/SatNav/Resources/BrnSatNavTileResourceType.cpp"
#include "../Gui/SatNav/BrnSatNavIcon.cpp"
#include "../Gui/SatNav/BrnMapManager.cpp"
