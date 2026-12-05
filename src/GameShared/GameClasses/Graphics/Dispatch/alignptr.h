#pragma once

#include "types.hpp"

// alignptr.h -- the global alignment helpers of the dispatch resource blocks.
//
// DWARF GameShared/GameClasses/Graphics/Dispatch/alignptr.h:67 `unsigned int alignsize(unsigned int size,
// unsigned int align)`, header-inline: ARTIST has no out-of-line copy and expands it at every use (the renderable
// sizers' `addi 3; rlwinm 0, 0, 0x1d` of CgsResource::RwRenderableResourceType::GetRenderableBasicResourceDescriptor
// 0x828A9704, the 16-byte round of the shader parameter blocks). The sibling off2ptr / ptr2off / alignptr templates
// the same header declares (:52 / :60 / :73) are not needed by any recovered body yet.
inline unsigned int alignsize(unsigned int size, unsigned int align)
{
    return (size + align - 1) & ~(align - 1);
}
