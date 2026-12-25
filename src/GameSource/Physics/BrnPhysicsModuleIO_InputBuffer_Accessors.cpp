#include "GameSource/Physics/BrnPhysicsModuleIO.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\BrnPhysicsModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts
#define CGS_ARTIST_FILE_BRNPHYSICSMODULEIO "..\\..\\..\\GameSource\\Physics/BrnPhysicsModuleIO.h"
// BrnPhysics::PhysicsModuleIO::InputBuffer accessors owned by the bare PhysicsModuleIO group,
// reconstructed from BURNOUT_X360_ARTIST.XEX. This TU bodies the four deep-member accessors:
//
//   GetVehicleDriverInterface() const       @ 0x8259F948 read  (bit 4) -> +142544 (DWARF :278)
//   GetVehicleEffectsInputInterface() const @ 0x8259F9F0 read  (bit 4) -> +147840 (DWARF :281)
//   GetGameActionQueue() const              @ 0x8259FE88 read  (bit 4) -> +338496 (DWARF :304)
//   GetGameActionQueue()                    @ 0x8279F3A0 write (bit 3) -> +338496 (DWARF :305)
//
// The const (read) handles test the read-lock bit; the non-const (write) handle tests the
// write-lock bit. Lock strings carry the trailing \n per X360 rodata. The remaining twelve
// InputBuffer accessors live in the sibling BrnPhysicsModuleIO_InputBuffer.cpp.

namespace BrnPhysics
{
namespace PhysicsModuleIO
{

}
}

// the two queue getters PhysicsModule::Update
// @0x825B0640 consumes -- the potential-contact queue feeds
// PotentialContactInterface::SetConstQueue, the overlap-pairs queue feeds
// Start/EndVehicleContactGeneration. Same lock-tripwire pattern as every getter above.
namespace BrnPhysics
{
namespace PhysicsModuleIO
{

}
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNPHYSICSMODULEIO
