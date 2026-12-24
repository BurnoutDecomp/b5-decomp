#ifndef BRN_SOUND_VEHICLES_ENGINES_BRN_ENGINES_H
#define BRN_SOUND_VEHICLES_ENGINES_BRN_ENGINES_H

#include "types.hpp"

// =============================================================================
// BrnSound::Vehicles::Engines  free/namespace-scope helpers
//   GameSource/Sound/Vehicles/Engines/BrnEngines.h (home) +
//   GameSource/Sound/Vehicles/Engines/BrnEngines.cpp
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   BoostEf  @ 0x826852E8 -- returns the address of the boost-effect sub-object.
// The two other names IDA cut short here are members of PhysicsControl (BrnPhysicsControl.cpp): "Physic" 0x82684510 is
// GetRandomEngineDataSet and "PhysicsC" 0x826C8708 is EngRevDataSet::GetEntry.
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{
namespace Engines
{

// Owner block whose boost-effect sub-object begins at +112 (X360 +0x70). The full
// boost-effect type is un-homed; here the sub-object is modelled as a named byte
// span so BoostEf can return its address BY NAME at the right place rather than by
// raw pointer arithmetic. (The X360 simply returns base + 0x70.)
struct EnginesBoostOwner
{
    u8 mau8Header[112]; // +0    opaque header preceding the boost sub-object
    u8 mau8BoostEffect[1]; // +112 start of the boost-effect sub-object (X360 +0x70)
};

// 0x826852E8. Return the address of the owner's boost-effect sub-object.
void* BoostEf(EnginesBoostOwner& arOwner);

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound

#endif // BRN_SOUND_VEHICLES_ENGINES_BRN_ENGINES_H
