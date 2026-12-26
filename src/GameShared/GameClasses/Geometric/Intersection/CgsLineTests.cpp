// ============================================================================
// GameShared/GameClasses/Geometric/Intersection/CgsLineTests.cpp
//
// CgsGeometric line/box intersection free functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX: TestLineStartEndAxisAlignedBox 0x82812498 and the two
// tests it expands. The tests ARTIST expands in other units are in the header.
// ============================================================================

#include "GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed assert messages
#include "GameShared/GameClasses/Numeric/CgsReciprocal.h"      // CgsNumeric::NewtonRaphsonReciprocal3
#include "rw/math/vpu/vector3_operation.h"                      // GetVector3_Zero / GetVector3_One
#include "types.hpp"

namespace CgsGeometric
{
    // ============================================================================================
    // THE LOOSE OCTREE'S FOUR-LANE LINE TESTS (2026-09-25, crash parity FX-FOLLOWUPS).
    // Inlined on the X360 into LooseOctree::LineTestRecursive @0x828BCF50; the addresses below are
    // the inlined copies there. Per-lane lowering of the VMX, in the console's operation order.
    // ============================================================================================
}
