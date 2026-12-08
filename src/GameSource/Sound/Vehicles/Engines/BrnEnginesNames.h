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

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound
