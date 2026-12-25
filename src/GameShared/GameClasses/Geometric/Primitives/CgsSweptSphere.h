#ifndef CGS_SWEPT_SPHERE_H
#define CGS_SWEPT_SPHERE_H

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3, Vector3Plus, VecFloat (rw::math::vpu aliases)

// ============================================================================
// GameShared/GameClasses/Geometric/Primitives/CgsSweptSphere.h
//
// CgsGeometric::SweptSphere -- a sphere swept along a direction (a capsule-like
// volume): a start position + radius packed in one Vector3Plus, and a sweep
// direction + length packed in a second. Used by the deformation system's
// per-frame continuous collision (maSweptSpheres in DeformableObject).
//
// Homed at its mirrored DWARF path
// (references/DecFIGS/dwarfdump/.../Geometric/Primitives/CgsSweptSphere.h:28).
// Embedded BY VALUE in DeformableObject (maSweptSpheres[24]) so its full layout
// is needed -- this is the real DWARF layout, not a placeholder.
//
// LAYOUT (DWARF :71-72): two 16-byte Vector3Plus lanes (sizeof == 32):
//   +0x00  Vector3Plus mPositionAndRadius    xyz = start centre, w = radius
//   +0x10  Vector3Plus mDirectionAndLength   xyz = sweep direction, w = length
//
// All methods are DECLARED-ONLY: their bodies live in the SweptSphere TU.
// ============================================================================

namespace CgsGeometric
{
    struct SweptSphere
    {
        // DWARF :36/:41 -- set from (pos, radius, dir, length) or from the two packed lanes.
        void Set(Vector3 lPosition, VecFloat lvfRadius, Vector3 lDirection, VecFloat lvfLength)   // DWARF :36
        {
            mPositionAndRadius.SetVector3(lPosition);
            mPositionAndRadius.SetPlus(lvfRadius);
            mDirectionAndLength.SetVector3(lDirection);
            mDirectionAndLength.SetPlus(lvfLength);
        }
        void Set(Vector3Plus lPositionAndRadius, Vector3Plus lDirectionAndLength)   // :41
        {
            mPositionAndRadius = lPositionAndRadius;
            mDirectionAndLength = lDirectionAndLength;
        }

        // The accessors ARTIST expands at every use (IntersectTriangle4SweptSphere 0x8283EF64..0x8283EFD8).
        const rw::math::vpu::Vector3 GetPosition() const { return mPositionAndRadius.GetVector3(); }     // :44
        VecFloat                     GetRadius() const { return mPositionAndRadius.GetPlus(); }          // :47
        const rw::math::vpu::Vector3 GetDirection() const { return mDirectionAndLength.GetVector3(); }   // :50
        VecFloat                     GetLength() const { return mDirectionAndLength.GetPlus(); }         // :53

        Vector3Plus GetPositionAndRadius() const { return mPositionAndRadius; }     // :56
        Vector3Plus GetDirectionAndLength() const { return mDirectionAndLength; }   // :59

        void SetPosition(Vector3 lPosition) { mPositionAndRadius.SetVector3(lPosition); }   // :63
        void SetRadius(VecFloat lvfRadius) { mPositionAndRadius.SetPlus(lvfRadius); }       // :67

    private:
        Vector3Plus mPositionAndRadius;    // +0x00 (DWARF :71) xyz = centre, w = radius
        Vector3Plus mDirectionAndLength;   // +0x10 (DWARF :72) xyz = direction, w = length
    };
}

#endif // CGS_SWEPT_SPHERE_H
