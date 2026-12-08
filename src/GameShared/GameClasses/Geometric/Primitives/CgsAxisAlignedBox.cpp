#include "GameShared/GameClasses/Geometric/Primitives/CgsAxisAlignedBox.h"
#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic_operation.h"

// ============================================================================
// CgsGeometric::AxisAlignedBox -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
//   CgsGeometric::AxisAlignedBox::Set           @ 0x823A6108   (this TU)
//   CgsGeometric::AxisAlignedBox::ContainsPoint @ 0x828AA398   (this TU)
//
// The point predicate preserves the original VMX mask and lane operations.
// ============================================================================

namespace CgsGeometric
{
    // ------------------------------------------------------------------------
    // Set @ 0x823A6108
    //
    //   li      r11, 0x10
    //   stvx128 v1, r0, r3      ; *(this+0x00) = lvMin   (16-byte vector store)
    //   stvx128 v2, r3, r11     ; *(this+0x10) = lvMax   (16-byte vector store)
    //   blr
    //
    // A trivial two-vector setter: copy the supplied min corner to mMin (+0x00)
    // and the max corner to mMax (+0x10). Each stvx128 writes a full 16 bytes,
    // so all four lanes (xyzw) are copied.
    // ------------------------------------------------------------------------
    void AxisAlignedBox::Set(Vector3 lvMin, Vector3 lvMax)
    {
        mMin = lvMin;   // stvx128 v1 -> this+0x00
        mMax = lvMax;   // stvx128 v2 -> this+0x10
    }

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
