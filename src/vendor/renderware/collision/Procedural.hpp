#pragma once

#include "vendor/renderware/collision/Aggregate.hpp"

namespace rw
{
namespace collision
{

// DWARF procedural.h:49 `struct Procedural : public Aggregate`. Its own members (protected
// Procedural(uint32_t, Aggregate::VTable *) at :54, Unfix :67, Refix :79 and Fixup :92) have no
// out-of-line copy of their own in ARTIST (the Fixup call of TriangleKDTreeProcedural::Fixup
// 0x82BB1184 lands on the Aggregate one), so the type stays the bare base the derived procedurals
// (ClusteredMesh, TriangleKDTreeProcedural) name.
struct Procedural : public Aggregate {};

} // namespace collision
} // namespace rw
