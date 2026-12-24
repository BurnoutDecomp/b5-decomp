#pragma once
// ============================================================================
// b5-decomp/src/GameSource/Game/GameBridgeControllerToX.h
//
// The includes the BrnGame::BrnGameModule controller-bridge family (GameSource/Unity/../Game/GameBridgeControllerToX.cpp) needs beyond
// the game module's own header. The bridge-local images it used to hold are gone: the bridges fill DirectorIO::ControllerInfo,
// Camera::Utils::DebugController::DebugControllerInfo and BrnWorld::PlayerVehicleControls, as DWARF declares their locals.
// ============================================================================

#include "types.hpp"
#include "GameShared/GameClasses/System/Input/CgsInputModuleIO.h" // CgsInput::InputIO::ActionInfo
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"       // CgsGui::GuiEventControllerInput* / ActiveUserIndex / Axis / SetLanguage
#include "GameSource/Director/Camera/Utils/BrnDebugController.h"  // DebugControllerInfo
#include "GameSource/Director/SharedIO/BrnDirectorControllerInfo.h" // DirectorIO::ControllerInfo
#include "GameSource/Input/GameInputActions.h"                    // EGameInputActions
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"             // BrnGui::GuiEventToggleChangeCarMessage (id 540)
