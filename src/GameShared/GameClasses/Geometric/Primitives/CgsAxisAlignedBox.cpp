#include "GameShared/GameClasses/Geometric/Primitives/CgsAxisAlignedBox.h"
#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic_operation.h"

// ============================================================================
// CgsGeometric::AxisAlignedBox -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
//   CgsGeometric::AxisAlignedBox::ContainsPoint @ 0x828AA398   (this TU)
//
// The point predicate preserves the original VMX mask and lane operations.
// ============================================================================

namespace CgsGeometric
{
    // ARTIST 0x828AA398 uses ordered lower bounds and the complement
    // of the ordered upper-bound compare before checking x, y and z. DWARF's locals for it
    // (CgsAxisAlignedBox.h:183..:185, the _compile units) are three Mask3: lGreaterThanMin
    // (CompGreaterThan: vcmpgtfp), lLessThanMax (CompLessThan: vcmpgefp + vnot) and lInside, built
    // from zero with the three lane inserts (Mask3::SetFalse, SetX / SetY / SetZ: vrlimi128 8,0 / 4,3 / 2,2)
    // and read back through the lane splats and MaskScalar::GetBool. The three masks are the
    // rw::math::vpu::Mask3 vocabulary (mask3.h), whose bodies this function witnesses.
    bool AxisAlignedBox::ContainsPoint(Vector3 lvPoint) const
    {
        using namespace rw::math::vpu;
        const Mask3 lGreaterThanMin = CompGreaterThan(lvPoint, mMin);
        const Mask3 lLessThanMax = CompLessThan(lvPoint, mMax);
        Mask3 lInside;
        lInside.SetFalse();
        lInside.SetX(And(lGreaterThanMin.GetX(), lLessThanMax.GetX()));
        lInside.SetY(And(lGreaterThanMin.GetY(), lLessThanMax.GetY()));
        lInside.SetZ(And(lGreaterThanMin.GetZ(), lLessThanMax.GetZ()));
        return lInside.GetX().GetBool() && lInside.GetY().GetBool() && lInside.GetZ().GetBool();
    }

}
