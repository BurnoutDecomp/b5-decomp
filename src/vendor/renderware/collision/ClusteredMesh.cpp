#include "vendor/renderware/collision/ClusteredMesh.hpp"

// rw::collision::ClusteredMesh -- reconstructed from BURNOUT_X360_ARTIST.XEX and the DecFIGS DWARF
// (clusteredmeshbase.h). Not recovered: Fixup @ 0x82BB31B8 (DWARF :157, static), which calls Aggregate::Fixup, reads a
// field at +0x90 of an arena-iterator block no dump describes, rebases the mesh's tree and cluster pointers, runs
// KDTree::Fixup 0x82BBBBE0 and stores the clustered-mesh vtable word. A loud trap stub, kept out of its only caller's
// translation unit (ClusteredMeshResourceType::FixUp) so the compiler cannot fold the call away.

namespace rw
{
namespace collision
{

s32 ClusteredMesh::Fixup(void*, core::arena::ArenaIterator*)
{
    __debugbreak();
    return 0;
}

} // namespace collision
} // namespace rw
