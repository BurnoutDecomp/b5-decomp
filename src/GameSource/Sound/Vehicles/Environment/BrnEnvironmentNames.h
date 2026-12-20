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
// DWARF BrnReverbEffect.cpp:36..:38: interned names built by sub_82C62C08 / sub_82C62C38 / sub_82C62C68 (0x83008668, 0x83008600,
// 0x830082DC), ahead of K_DefaultSendName in the table. ReverbEffect never reads them (ARTIST 0x826BA590 reads
// GlobalReverbVoiceSpec's name arrays instead).
static const CgsSound::Playback::Name K_ParamReverbTime("ParamReverbTime");
static const CgsSound::Playback::Name K_ParamReverbSpaceSize("ParamReverbSpaceSize");
static const CgsSound::Playback::Name K_ParamReverbBrightness("ParamReverbBrightness");
static const CgsSound::Playback::Name K_DefaultSendName("Send01");

} // namespace Environment
} // namespace Vehicles
} // namespace BrnSound
