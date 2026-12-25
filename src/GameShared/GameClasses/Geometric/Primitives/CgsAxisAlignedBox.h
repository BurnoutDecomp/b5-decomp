#ifndef CGS_AXIS_ALIGNED_BOX_H
#define CGS_AXIS_ALIGNED_BOX_H

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3 alias (rw::math::vpu::Vector3)
#include "SDKs/EATech/include/rw/math/vpu/mask3_operation.h"   // ContainsPoint
#include "rw/math/fpu/constants.h"   // MIN_FLOAT / MAX_FLOAT (SetInvalid)

// ============================================================================
// GameShared/GameClasses/Geometric/Primitives/CgsAxisAlignedBox.h
//
// CgsGeometric::AxisAlignedBox -- an axis-aligned bounding box stored as two
// 16-byte vectors: the minimum corner at +0x00 and the maximum corner at +0x10.
// OWNING home reconstructed from the X360 ARTIST build.
//
// LAYOUT (proven by the asm store/load targets):
//   Set         @ 0x823A6108   stvx128 v1 -> this+0x00, stvx128 v2 -> this+0x10
//   ContainsPoint @ 0x828AA398 lvx128  this+0x00 (min), lvx128 this+0x10 (max)
//
//   +0x00  Vector3 mMin   (minimum corner; xyz used, w lane spare)
//   +0x10  Vector3 mMax   (maximum corner; xyz used, w lane spare)
//   sizeof == 32
//
// Member names INFERRED from the two-vector min/max shape (the DWARF has no
// entry for this TU); offsets proven by the +0/+0x10 vector stores & loads.
// ============================================================================

namespace CgsGeometric
{
    struct AxisAlignedBox
    {
        Vector3 mMin;   // +0x00  minimum corner
        Vector3 mMax;   // +0x10  maximum corner

        // DWARF CgsAxisAlignedBox.h:52 GetMin / :55 GetMax / :58 SetMin / :61 SetMax: header-inline accessors of the two corners.
        // The generators' line boxes and leaf tests read them inline (PS3 line table: CgsAxisAlignedBox.h:131 / :137 / :143 / :149).
        Vector3 GetMin() const { return mMin; }
        Vector3 GetMax() const { return mMax; }
        void SetMin(Vector3 lMin) { mMin = lMin; }
        void SetMax(Vector3 lMax) { mMax = lMax; }

        // DWARF CgsAxisAlignedBox.h:65, header-inline. FLAG: no build at hand calls it, so the two values are inferred: ARTIST's
        // units that parse this header hold MIN_FLOAT and MAX_FLOAT side by side (0x8208F5E8 / 0x8208F5EC here, also the small
        // frustum and traffic jobs, 0x82187D50 and 0x82100704), and no other inline of those units names MIN_FLOAT.
        void SetInvalid()
        {
            mMin = Vector3(rw::math::fpu::MAX_FLOAT, rw::math::fpu::MAX_FLOAT, rw::math::fpu::MAX_FLOAT);
            mMax = Vector3(rw::math::fpu::MIN_FLOAT, rw::math::fpu::MIN_FLOAT, rw::math::fpu::MIN_FLOAT);
        }

        // Set, ARTIST 0x823A6108: header-inline (PS3 line table: CgsAxisAlignedBox.h:117 / :118 inside IntersectTriangleBox;
        // ARTIST expands it there at 0x82840808 / 0x82840834).
        void Set(Vector3 lvMin, Vector3 lvMax)
        {
            mMin = lvMin;
            mMax = lvMax;
        }

        // DWARF CgsAxisAlignedBox.h:183..:185 (three Mask3: lGreaterThanMin, lLessThanMax, lInside), body to :197. ARTIST 0x828AA398: ordered
        // lower bounds and the complement of the ordered upper-bound compare, joined lane by lane, x then y then z.
        bool ContainsPoint(Vector3 lvPoint) const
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

        // DWARF CgsAxisAlignedBox.h:70 / :84 / :88, header-inline: SimpleVehiclePhysics::GetSimpleVehicleBox expands all three
        // (the grown corners 0x82602BF4 / 0x82602BF8, the centre 0x82602C10 / 0x82602C58, the half extents 0x82602C7C).
        void Extend(Vector3 lPoint)
        {
            mMin = rw::math::vpu::Min(mMin, lPoint);
            mMax = rw::math::vpu::Max(mMax, lPoint);
        }
        Vector3 GetCentrePos() const { return (mMin + mMax) * rw::math::vpu::GetVecFloat_Half(); }
        Vector3 GetHalfExtents() const { return mMax - GetCentrePos(); }
    };
}

#endif // CGS_AXIS_ALIGNED_BOX_H
