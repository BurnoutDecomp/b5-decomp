// BrnGuiComponentUnity: one of ARTIST's unity translation units (DWARF compile unit BrnGuiComponentUnity.cpp),
// ARTIST 0x82410BF0-0x8244337C. Each member also compiles on its own; this file holds only their includes.
// Include form: as ARTIST's other unity TUs' __FILE__ strings show (relative to this directory).
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 179/187 transitions forward);
// Each pass runs HUD, Permanent, Screen, Overlay, Shared (the first: 0x82410E30, 0x82415AA8, 0x82416690, 0x8241C120, 0x8241C1F0), and the
// startup table registers the HUD constants (slots 0x82CD0954..0x82CD0988) before Screen's (0x82CD098C..) and Shared's (0x82CD0998).
// BrnCursor.cpp opens the Screen members: its five constants stand at 0x8204C5AC..0x8204C5BC, behind BrnShowtimeMessageComponent.cpp's and before
// BrnGuiNetworkPlayerStats.cpp's. The headers below come first for the block's head (0x8204B5E0..0x8204B838) and the startup table.

#include "GameSource/Network/Parameters/BrnNetworkPlayerParams.h"   // its 0.85 (KF_CAR_DEFORMED_AMOUNT) is 0x8204B764
#include "GameSource/Gui/Flow/Screen/Components/BrnCursor.h"
#include <cfloat>   // FLT_MAX (flt_8204F664 == 0x7F7FFFFF)
// ARTIST 0x82CD0898..0x82CD0950: this unity runs the GUI default values and VEC_EPSILON, then BrnGameStateSharedIO.h's constants and the
// triangle / traffic group.
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"
#include "GameSource/GameState/BrnGameStateSharedIO.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"          // GuiEventMapCursorStatus
#include <cmath>    // std::fabs (SetDelta's and SetPosition's asserts)
#include "rw/math/vpu/vector2_operation.h"   // vpu::operator!= (SetPosition's position compare), Magnitude, Dot
#include "../Gui/Flow/HUD/Components/BrnInGameMessagesComponent.cpp"
#include "../Gui/Flow/PreEvent/Components/BrnPreRaceMessagesComponent.cpp"  // no function of it is linked; its constants are 0x8204B858 / 0x8204B868
#include "../Gui/Flow/HUD/Components/BrnNorthIndicator.cpp"
#include "../Gui/Flow/HUD/Components/BrnCompassComponent.cpp"
#include "../Gui/Flow/HUD/Components/BrnPaybackComponent.cpp"
#include "../Gui/Flow/HUD/Components/BrnSingleMetric.cpp"  // no function of it is linked; its constants are 0x8204B8B0..0x8204B8D3
#include "../Gui/Flow/HUD/Components/BrnFractionMetric.cpp"  // no function of it is linked; its constants are 0x8204B8D4..0x8204B917
#include "../Gui/Flow/HUD/Components/BrnBoostMessageItem.cpp"
#include "../Gui/Flow/HUD/Components/BrnBoostMessageManager.cpp"
#include "../Gui/Flow/HUD/Components/BrnBoostMessageSlot.cpp"
#include "../Gui/Flow/HUD/Components/BrnPositionIndicator.cpp"
#include "../Gui/Flow/HUD/Components/BrnDistrictMarker.cpp"
#include "../Gui/Flow/HUD/Components/BrnEventInfo.cpp"
#include "../Gui/Flow/HUD/Components/BrnPlayerPositionTable.cpp"
#include "../Gui/Flow/HUD/Components/BrnPlayerPositionSingle.cpp"
#include "../Gui/Flow/HUD/Components/BrnRoadRuleComponent.cpp"
#include "../Gui/Flow/HUD/Components/BrnFriendsList.cpp"
#include "../Gui/Flow/HUD/Components/BrnFriendsListEntry.cpp"
#include "../Gui/Flow/HUD/Components/BrnFriendsListChangeIcon.cpp"
#include "../Gui/Flow/HUD/Components/BrnJunctionInfoComponent.cpp"
#include "../Gui/Flow/HUD/Components/BrnOdometerComponent.cpp"
#include "../Gui/Flow/HUD/Components/BrnRoadRuleShotComponent.cpp"
#include "../Gui/Flow/HUD/Components/BrnOnlineTimeoutTimerComponent.cpp"
#include "../Gui/Flow/HUD/Components/BrnFreeburnChallengeStartComponent.cpp"
#include "../Gui/Flow/HUD/Components/BrnChallengeSelector.cpp"
#include "../Gui/Flow/Permanent/Components/BrnEATraxInGameComponent.cpp"
#include "../Gui/Flow/Permanent/Components/BrnAchievementPopupComponent.cpp"
#include "../Gui/Flow/Permanent/Components/BrnOnlineInviteMessageComponent.cpp"
#include "../Gui/Flow/Permanent/Components/BrnSaveIconComponent.cpp"
#include "../Gui/Flow/Permanent/Components/BrnShowtimeMessageComponent.cpp"
#include "../Gui/Flow/Screen/Components/BrnCursor.cpp"
#include "../Gui/Flow/Screen/Components/BrnGuiNetworkPlayerStats.cpp"
#include "../Gui/Flow/Screen/Components/BrnGuiNetworkRouteInfo.cpp"
#include "../Gui/Flow/Screen/Components/BrnDriveThruMapPanel.cpp"
#include "../Gui/Flow/Screen/Components/BrnRivalMapPanel.cpp"
#include "../Gui/Flow/Screen/Components/BrnEventPanel.cpp"
#include "../Gui/Flow/Screen/Components/BrnRoadPanel.cpp"
#include "../Gui/Flow/Screen/Components/BrnCrashNavPanel.cpp"
#include "../Gui/Flow/Screen/Components/BrnCrashNavLegend.cpp"
#include "../Gui/Flow/Screen/Components/BrnCrashNavBorough.cpp"
#include "../Gui/Flow/Screen/Components/BrnSelectRoutes.cpp"
#include "../Gui/Flow/Screen/Components/BrnRivalTableCell.cpp"
#include "../Gui/Flow/Screen/Components/BrnLeaderboardTableComponent.cpp"
#include "../Gui/Flow/Screen/Components/BrnLeaderboardColumnComponent.cpp"
#include "../Gui/Flow/Screen/Components/BrnEATraxMenuComponent.cpp"
#include "../Gui/Flow/Screen/Components/BrnImageGallerySelectable.cpp"
#include "../Gui/Flow/Screen/Components/BrnImageGalleryCarouselSelectable.cpp"
#include "../Gui/Flow/Screen/Components/BrnImageGalleryCarouselItem.cpp"
#include "../Gui/Flow/Screen/Components/BrnOnlineLoadingPlayer.cpp"
#include "../Gui/Flow/Screen/Components/BrnOnlinePreEventMessages.cpp"
#include "../Gui/Flow/Screen/Components/BrnLicenseComponent.cpp"
#include "../Gui/Flow/Screen/Components/BrnPhotoBoothComponent.cpp"
#include "../Gui/Flow/Screen/Components/BrnCarSelectOnlineCountdown.cpp"
#include "../Gui/Flow/Screen/Components/BrnCarSelectOnlinePlayerList.cpp"
#include "../Gui/Components/BrnCarSelectOnlinePlayerListItem.cpp"  // UNITY_MAP member 24 (the x360 tree keeps it under Gui/Components/)
#include "../Gui/BrnChallengeListComponent.cpp"  // UNITY_MAP member 25 (the x360 tree keeps it under Gui/)
#include "../Gui/Flow/Screen/Components/BrnLargeCarComponent.cpp"
#include "../Gui/Flow/Screen/Components/BrnCarouselSliderBar.cpp"
#include "../Gui/Flow/Screen/Components/BrnManufacturerIcon.cpp"
#include "../Gui/Flow/Overlay/Components/BrnOverlayComponent.cpp"
#include "../Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptIconComponent.cpp"
#include "../Gui/Flow/Shared/FlaptComponents/BrnFlaptButtonIcon.cpp"
#include "../Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptTimerFieldComponent.cpp"
#include "../Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptRoadSignIconComponent.cpp"
#include "../Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptComponentUtils.cpp"
#include "../Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptInterpolatorComponent.cpp"
#include "../Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptHelpItem.cpp"
