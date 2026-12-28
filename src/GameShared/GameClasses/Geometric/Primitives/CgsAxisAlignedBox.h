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

        // DWARF CgsAxisAlignedBox.h:65. Declared only: no build holds a compiled copy or a caller, so the body is not known.
        void SetInvalid();
        // PLACEHOLDER, not original code. ARTIST keeps this constant at 0x82001738 (and 0x8200D958, 0x82014428, 0x82020AF8,
        // 0x82029B6C, 0x82034E18, 0x8203B6C8, 0x8204B5F8, 0x82054BC8, 0x820589D0, 0x8205A698, 0x8205DAB8, 0x82063908, 0x82065298,
        // 0x8206B5F8, 0x8206F118, 0x8207A8F8, 0x8207C218, 0x82085398, 0x82086F68, 0x8208C228, 0x8208F5E8, 0x8209D7A8, 0x8209FAEC,
        // 0x820A3668, 0x820AA0D8, 0x820BA238, 0x820C0B88, 0x820C3B38, 0x820C8C58, 0x820CA14C, 0x820CD798, 0x820D16C8, 0x820D87A8,
        // 0x820DA7C0, 0x820DB560, 0x820DBFB0, 0x820DF498, 0x820E0668, 0x820E5888, 0x820F1038, 0x820F1E64, 0x820F2598, 0x820F6FDC,
        // 0x820FF468, 0x821007C8, 0x82101180, 0x8210122C, 0x821012B0, 0x82101688, 0x821489F4, 0x82148A44, 0x82148A94) although nothing
        // in it reads it; a function of a header must have named it, and no build shows which. This one only keeps the word in place
        // and is never called. It is not beside the constant (rw/math/fpu/constants.h): units that see only that header hold MAX_FLOAT
        // alone or neither (0x820E8A44..0x820E8A48, 0x820DE384..0x820DE388), so the reader stood in another one. SetInvalid above is a
        // likely one in part of the units.
        static f32 PlaceholderReader_MIN_FLOAT() { return rw::math::fpu::MIN_FLOAT; }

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
