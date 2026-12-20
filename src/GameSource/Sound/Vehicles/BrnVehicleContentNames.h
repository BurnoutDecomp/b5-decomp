#pragma once

#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"   // CgsSound::Playback::Name

namespace BrnSound
{
namespace Vehicles
{

// DWARF BrnPlayerVehicleStateManager.cpp:27 / :34 / :35 `const Name K_SURFACES_BANK_NAME / K_IN_AIR_CONTENT_NAME /
// K_SKIDS_CONTENT_NAME` (no `extern`: internal linkage). ARTIST holds one copy of each (0x83008288, 0x8300A6AC, 0x82FFBF74), built
// by the start-up initialisers 0x82C61C00 / 0x82C61D00 / 0x82C61D30, and every effect that looks a bank up by name reads that word
// (SkidEffect::Attach 0x826F3D48 reads the skids name). The files ARTIST built as one unit share them through this header, so the
// unity TU defines each once (pragma once) and each separately compiled member gets its own copy.
static const CgsSound::Playback::Name K_SURFACES_BANK_NAME("surface_patch_bank.abi");
// DWARF cpp:29 / :31 / :32, between the surfaces and the in-air names (ARTIST 0x82C61C70 / 0x82C61CA0 / 0x82C61CD0 -> 0x83008454 /
// 0x830060CC / 0x83006008, strings read from the thunks): no ARTIST function reads them by name, the DWARF order and the exact
// MakeHash bodies place them.
static const CgsSound::Playback::Name K_TURBO_SUPRAAKTURBOPATCHBANK("SupraAKTurboPatchBank.abi");
static const CgsSound::Playback::Name K_TURBO_BANK("TURBO_BANK");
static const CgsSound::Playback::Name K_GEARWHINE_BANK("GearWhinePatchBank.abi");
static const CgsSound::Playback::Name K_IN_AIR_CONTENT_NAME("inair.abi");
static const CgsSound::Playback::Name K_SKIDS_CONTENT_NAME("Skids.abi");

} // namespace Vehicles
} // namespace BrnSound
