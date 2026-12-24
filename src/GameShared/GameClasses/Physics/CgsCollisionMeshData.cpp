#include "GameShared/GameClasses/Physics/CgsCollisionMeshData.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // ARTIST: VEC_EPSILON after the simulation module's constants (0x82CD2F64)
#include "rw/core/base/rwptr/ptrnative.h"   // rw::RwPtrAddOffset / RwPtrSubtractOffset

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsPhysics::CollisionMeshData::FixDown @ 0x828A5F78
//   CgsPhysics::CollisionMeshData::FixUp   @ 0x828A5F90
//
// These (un)relocate the embedded collision-volume pointer around a resource load. The
// caller (CgsResource::ClusteredMeshResourceType::FixUp/FixDown) passes the load-base
// delta as the argument. FixDown subtracts the delta to turn an absolute pointer back
// into a serialised offset; FixUp adds it to turn a serialised offset back into a live
// pointer. Both are no-ops when the volume pointer is null (a clustered mesh with no
// collision payload). Member accessed by name (mpCollisionVolume); the delta arrives as
// a raw integer cast through void* at the call site.

namespace CgsPhysics
{
    void CollisionMeshData::FixDown(void* lpBaseAddr)
    {
        // DWARF (CgsPhysicsUnity.cpp) lists rw::RwPtrSubtractOffset<rw::collision::Volume>: the delta is the offset argument.
        if (mpCollisionVolume)
            mpCollisionVolume = rw::RwPtrSubtractOffset(mpCollisionVolume, reinterpret_cast<TargetPtr>(lpBaseAddr));
    }

    void CollisionMeshData::FixUp(void* lpBaseAddr)
    {
        if (mpCollisionVolume)
            mpCollisionVolume = rw::RwPtrAddOffset(mpCollisionVolume, reinterpret_cast<TargetPtr>(lpBaseAddr));
    }
}
