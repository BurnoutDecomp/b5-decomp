#pragma once

#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"   // CgsSound::Playback::Name

namespace BrnSound
{
namespace Vehicles
{
namespace Environment
{

// DWARF BrnReverbEffect.cpp:40 `const Name K_DefaultSendName` (no `extern`: internal linkage), a name object of the
// Environment unity members. ARTIST holds its single copy at 0x8300A6E8, built by sub_82C62C98 after the three
// K_ParamReverb* names (CarStereoEffect::Attach 0x826F5400 reads it from there); the Environment .cpp files that ARTIST built
// as one unit share it through this header, so the unity TU defines it once (pragma once) and each separately compiled
// member gets its own copy (the same arrangement as Engines' BrnEnginesNames.h, whose copy sits at 0x8300A6E4).
static const CgsSound::Playback::Name K_DefaultSendName("Send01");

} // namespace Environment
} // namespace Vehicles
} // namespace BrnSound
