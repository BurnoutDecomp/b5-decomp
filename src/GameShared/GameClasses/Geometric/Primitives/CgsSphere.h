#ifndef CGS_SPHERE_H
#define CGS_SPHERE_H

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3 / Vector3Plus / VecFloat aliases (rw::math::vpu)

// ============================================================================
// GameShared/GameClasses/Geometric/Primitives/CgsSphere.h
//
// CgsGeometric::Sphere -- a bounding sphere packed into a single 16-byte vector:
// the centre position in the x/y/z lanes and the radius in the w lane. OWNING
// home reconstructed from the X360 ARTIST build.
//
// LAYOUT (proven by the asm):
//   GetPosition @ 0x825B27F8   lvx128 v0, this; stvx128 v0, out   (whole vector)
//   GetRadius   @ 0x825BD1F8   lvx128 v0, this; vspltw v0,v0,3    (lane 3 = w)
//
//   +0x00  Vector3Plus mData   xyz = centre, w = radius
//   sizeof == 16
//
// DecFIGS CgsSphere.h names Vector3Plus mData. ARTIST confirms the single
// 16-byte load in both getters and the lane-3 splat that extracts the radius.
// ============================================================================

namespace CgsGeometric
{
    struct Sphere
    {
        Vector3Plus mData;   // +0x00  xyz = centre position, w = radius

        // DWARF CgsSphere.h:34: position and radius together (ARTIST SpatialPartition::AllocEntity 0x828B116C..0x828B1184: the position
        // vector takes the old w lane (vrlimi128), then the splatted radius goes into w (vrlimi128), one store).
        void Set(Vector3 lPosition, VecFloat lfRadius) { mData.SetVector3(lPosition); mData.SetPlus(lfRadius); }

        // GetPosition @ 0x825B27F8 -- return the whole packed vector (the asm
        // copies all four lanes verbatim; xyz is the centre, w trails along).
        // The X360 ABI returns the 16-byte value via a hidden sret pointer (r3).
        // Defined in the class: DWARF CgsSphere.h:37, and DecFIGS has no CgsSphere.cpp.
        Vector3Plus GetData() const { return mData; }   // DWARF CgsSphere.h, read by the four-triangle tests
        Vector3 GetPosition() const { return Vector3(mData.mV); }

        // GetRadius @ 0x825BD1F8 -- return the radius broadcast across all four
        // lanes (vspltw v0,v0,3 splats the w lane). The result is a VecFloat
        // (one float in every lane), again returned via the sret pointer.
        // Defined in the class: DWARF CgsSphere.h:40. Written as the VecFloat(VecFloatRef<W>) conversion of the w lane
        // (DWARF lists VecFloat<VectorAxisW> beside GetRadius in LooseOctree::VolumeTestRecursive's call list); inlined, its
        // union copy is the dead stack store ARTIST keeps in Frustum::IsSphereInFrustum (stvx128 at 0x828AF048).
        VecFloat GetRadius() const { return VecFloat(mData.GetPlus()); }

        // DWARF CgsSphere.h:47 / :51: the position and the radius go into the packed vector through Vector3Plus's lane
        // inserts (vector3plus_type_inline.h:381 SetVector3 / :170 SetPlus: ARTIST ProcessVolumeTestDeepest 0x828D4548..0x828D455C
        // runs two `vrlimi128` over the stack copy).
        void SetPosition(Vector3 lPosition) { mData.SetVector3(lPosition); }
        void SetRadius(VecFloat lfRadius) { mData.SetPlus(lfRadius); }

        // DWARF CgsSphere.h:58. ARTIST VehicleManager::Construct 0x8263C664 stores one zero vector.
        void Clear() { mData.SetZero(); }
    };
}

#endif // CGS_SPHERE_H
