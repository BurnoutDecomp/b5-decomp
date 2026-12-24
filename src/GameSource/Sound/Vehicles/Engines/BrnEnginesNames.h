#pragma once

#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"   // CgsSound::Playback::Name

namespace BrnSound
{
namespace Vehicles
{
namespace Engines
{

// DWARF BrnDualGinsuEffect.cpp:70 `const Name K_DefaultSendName` (no `extern`: internal linkage), a name object of the
// Engines unity members. ARTIST holds its single copy at 0x8300A6E4 (BoostEffect::Attach 0x826F2970 and
// DualGinsuExhaustEffect::Attach 0x826F276C read it from there); the Engines .cpp files that ARTIST built as one unit share it
// through this header, so the unity TU defines it once (pragma once) and each separately compiled member gets its own copy.
static const CgsSound::Playback::Name K_DefaultSendName("Send01");

// DWARF BrnDualGinsuEffect.cpp:71..:87: the names defined between the two shared ones, kept here in DWARF's order.
static const CgsSound::Playback::Name K_GinsuSlotName("GinsuSlot");                 // 0x830060C4
static const CgsSound::Playback::Name K_PanningAngle("PanningAngle");               // 0x8300A6F0
static const CgsSound::Playback::Name K_PanningDistance("PanningDistance");         // 0x82FFBDD8
static const CgsSound::Playback::Name K_PanningSize("PanningSize");                 // 0x83006020
static const CgsSound::Playback::Name K_PanningTwist("PanningTwist");               // 0x830083FC
static const CgsSound::Playback::Name K_PanningCentreLevel("PanningCentreLevel");   // 0x83008384
static const CgsSound::Playback::Name K_PanningMainLevel("PanningMainLevel");       // 0x83005F20
static const CgsSound::Playback::Name K_PanningLfeLevel("PanningLfeLevel");         // 0x83005FB8
static const CgsSound::Playback::Name K_SimplePanningAzimuth("SimplePanningAzimuth");         // 0x83008188
static const CgsSound::Playback::Name K_SimplePanningRadius("SimplePanningRadius");           // 0x83005F2C
static const CgsSound::Playback::Name K_SimplePanningCentreLevel("SimplePanningCentreLevel"); // 0x8300602C
static const CgsSound::Playback::Name K_SimplePanningMainLevel("SimplePanningMainLevel");     // 0x82FFDF18
static const CgsSound::Playback::Name K_SimplePanningLfeLevel("SimplePanningLfeLevel");       // 0x83008338

// DWARF BrnDualGinsuEffect.cpp:88 `const Name K_REVERSE_WHINE_NAME` (ARTIST 0x830083F0): the reverse-whine wave, read by
// DualGinsuExhaustEffect::Attach 0x826F2690, whose bodies sit in BrnDualGinsuExhaustEffect.cpp in this tree; shared like
// K_DefaultSendName so each separately compiled member has it.
static const CgsSound::Playback::Name K_REVERSE_WHINE_NAME(
    "gamedb://burnout5/Burnout/Sound/GlobalWaves/ReverseWhine.wav.WaveFile?ID=584565");

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound
