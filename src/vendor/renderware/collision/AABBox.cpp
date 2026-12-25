#include "vendor/renderware/collision/AABBox.hpp"
#include "rw/math/vpu/matrix44affine_operation.h"

namespace rw
{
namespace collision
{

const f32 AABBox::KF_HALF = 0.5f;

// DWARF aabbox.h:74; ARTIST 0x82BAC980 (see AABBox.hpp). The arguments are unused: nothing in a box needs rebasing.
u32 AABBoxMemoryDumpPolicy::Fixup(void* /*lpPtr*/, core::arena::ArenaIterator* /*lpIterator*/)
{
    return 1;
}

} // namespace collision
} // namespace rw
