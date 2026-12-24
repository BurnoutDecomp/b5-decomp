// ============================================================================
// BrnEngines.cpp -- BrnSound::Vehicles::Engines namespace-scope helpers.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   BoostEf  @ 0x826852E8
// (0x82684510 and 0x826C8708 are PhysicsControl::GetRandomEngineDataSet and EngRevDataSet::GetEntry: see BrnPhysicsControl.)
//
// Cited by X360 address only -- no reference-source provenance.
// ============================================================================

#include "GameSource/Sound/Vehicles/Engines/BrnEngines.h"

namespace BrnSound
{
namespace Vehicles
{
namespace Engines
{

// 0x826852E8. The X360 returns base + 0x70 -- the address of the boost-effect
// sub-object embedded in the owner. Return that sub-object's address by name.
void* BoostEf(EnginesBoostOwner& arOwner)
{
    return arOwner.mau8BoostEffect;
}

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound
