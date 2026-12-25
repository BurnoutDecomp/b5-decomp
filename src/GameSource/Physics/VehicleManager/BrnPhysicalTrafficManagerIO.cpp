// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. ArticulatedJointCreateBuffer::FlagJointToBeCreated 0x825C23B0): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameSource/Physics/VehicleManager/BrnPhysicalTrafficManagerIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

// The original defines FlagJointToBeCreated / FlagJointToBeRemoved inline below the class in the header
// (DWARF declarations h:76 / h:82); ARTIST's out-of-line copies (0x825C23B0 / 0x825C24F8) assert on
// that header, lines 183 / 195, under this include spelling (string 0x82093930).
#define BRN_PHYSICALTRAFFICMANAGERIO_H_FILE "..\\..\\..\\GameSource\\Physics/VehicleManager/BrnPhysicalTrafficManagerIO.h"

// BrnPhysics::Vehicle::ArticulatedJointCreateBuffer -- the two frame-batch "flag a joint" methods.
// Reconstructed from BURNOUT_X360_ARTIST.XEX.

namespace BrnPhysics
{
namespace Vehicle
{

}
}
