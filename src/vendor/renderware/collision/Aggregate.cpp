#include "vendor/renderware/collision/Aggregate.hpp"

// ===========================================================================
// rw::collision::Aggregate -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
//   Aggregate::Fixup  @ 0x82BBBBD8
//
// ARTIST's entry at 0x82BBBBD8 branches to the folded leaf at 0x82BAC980.
// That leaf returns 1 (li r3, 1; blr). ClusteredMesh and TriangleKDTreeProcedural
// test the result before performing their own fixups. The XDK object emits
// the leaf directly, so it differs from the four-byte linked entry.
// ===========================================================================

namespace rw
{
namespace collision
{

int Aggregate::Fixup()
{
    return 1;   // ARTIST 0x82BAC980.
}

} // namespace collision
} // namespace rw
