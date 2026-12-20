// BrnGuiScreenUnity: one of ARTIST's unity translation units (DWARF compile unit BrnGuiScreenUnity.cpp),
// ARTIST 0x824B3CB0-0x824E20E8. Each member also compiles on its own; this file holds only their includes.
// Include form: as ARTIST's other unity TUs' __FILE__ strings show (relative to this directory).
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 145/154 transitions forward);
// BrnCrashNavSettings.cpp comes before BrnCrashNavMapMain.cpp: ARTIST's _cinit table (slots 0x82CD0EA8..0x82CD1CA0) registers their start-up
// initializers in that order.

#include "../Gui/Flow/PostEvent/States/Offline/BrnOfflineInstantResults.cpp"
#include "../Gui/Flow/PostEvent/States/Showtime/BrnShowtimeInstantResults.cpp"
#include "../Gui/Flow/PreEvent/States/BrnPreRaceFlyBy.cpp"
#include "../Gui/Flow/Screen/States/BrnBrnDebug.cpp"
#include "../Gui/Flow/Screen/States/BrnCarSelectLivery.cpp"
#include "../Gui/Flow/Screen/States/BrnCarSelectMain.cpp"
#include "../Gui/Flow/Screen/States/BrnCarSelectVehicle.cpp"
#include "../Gui/Flow/Screen/States/BrnCarSelectUnlock.cpp"
#include "../Gui/Flow/Screen/States/BrnCrashNavStats.cpp"
#include "../Gui/Flow/Screen/States/BrnCrashNavEnterOnline.cpp"
#include "../Gui/Flow/Screen/States/BrnCrashNavEnterOnlineMod.cpp"
#include "../Gui/Flow/Screen/States/BrnCrashNavMap.cpp"
#include "../Gui/Flow/Screen/States/BrnCrashNavMapEvent.cpp"
#include "../Gui/Flow/Screen/States/BrnCrashNavProfile.cpp"
#include "../Gui/Flow/Screen/States/BrnCrashNavOptions.cpp"
#include "../Gui/Flow/Screen/States/BrnCrashNavAccountManagement.cpp"
#include "../Gui/Flow/Screen/States/BrnCrashNavColourCalibrate.cpp"
#include "../Gui/Flow/Screen/States/BrnCrashNavDriverDetails.cpp"
#include "../Gui/Flow/Screen/States/BrnCrashNavTrax.cpp"
#include "../Gui/Flow/Screen/States/BrnCredits.cpp"
#include "../Gui/Flow/Screen/States/BrnPauseScreen.cpp"
#include "../Gui/Flow/Screen/States/BrnVideo.cpp"
#include "../Gui/Flow/Screen/States/BrnInGame.cpp"
#include "../Gui/Flow/Screen/States/BrnScreenLoading.cpp"
#include "../Gui/Flow/Screen/States/BrnIntro.cpp"
#include "../Gui/Flow/Screen/States/BrnCrashNavMapMain.cpp"
#include "../Gui/Flow/Screen/States/BrnCrashNavSettings.cpp"
#include "../Gui/Flow/PostEvent/States/Offline/BrnCompletedGame.cpp"
#include "../Gui/Flow/PostEvent/States/Offline/BrnOfflineRivalShutdown.cpp"
#include "../Gui/Flow/PostEvent/States/Offline/BrnOfflineTrophyCarUnlock.cpp"
