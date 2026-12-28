#include "rw/math/vpu/types.h"   // rw::math::vpu::Vector3
#include "types.hpp"             // f32

// rw::physics::ComputeFatBoxInertia, ARTIST 0x82BC6C80.
//
// A box with the half extents x, y, z grown by a fatness (its Minkowski sum with a sphere of that
// radius): writes the diagonal inertia per unit of mass and returns the volume.
// No build has debug data for it: the parameter and local names are ours. ARTIST clamps the three
// parameters in place, x first (0x82BC6CFC..0x82BC6D10).
//
// Constants: 0.5 0x82001DA0, 0.05 0x820047C8, 1.0e-7 0x820F5E68, 2.0 0x82001D9C, 1/3 0x820065E0,
// 8.0 0x82004C88, 2/3 0x8200AECC, 2 pi 0x82001C94.

namespace rw
{
namespace physics
{

f32 ComputeFatBoxInertia(f32 lfHalfX, f32 lfHalfY, f32 lfHalfZ, f32 lfFatness,
                         rw::math::vpu::Vector3& lrInertia)
{
    // The thinnest box allowed is a twentieth of the largest fat half extent.
    const f32 lfLargestYZ = (lfHalfY - lfHalfZ >= 0.0f) ? lfHalfY : lfHalfZ;
    const f32 lfLargest   = (lfHalfX - lfLargestYZ >= 0.0f) ? lfHalfX : lfLargestYZ;
    const f32 lfThickness = (lfLargest + lfFatness) * 0.05f;   // 0x820047C8
    const f32 lfMinimum   = ((lfThickness - 1.0e-7f >= 0.0f) ? lfThickness : 1.0e-7f) - lfFatness;   // 0x820F5E68

    lfHalfX = (lfHalfX - lfMinimum >= 0.0f) ? lfHalfX : lfMinimum;
    lfHalfY = (lfHalfY - lfMinimum >= 0.0f) ? lfHalfY : lfMinimum;
    lfHalfZ = (lfHalfZ - lfMinimum >= 0.0f) ? lfHalfZ : lfMinimum;

    const f32 lfHalfFatnessSquared = lfFatness * lfFatness * 0.5f;

    lrInertia = rw::math::vpu::Vector3(
        (lfHalfY * lfHalfY + lfHalfZ * lfHalfZ + 2.0f * lfFatness * (lfHalfY + lfHalfZ)) * 0.33333334f + lfHalfFatnessSquared,   // 0x820065E0
        (lfHalfX * lfHalfX + lfHalfZ * lfHalfZ + 2.0f * lfFatness * (lfHalfX + lfHalfZ)) * 0.33333334f + lfHalfFatnessSquared,   // 0x820065E0
        (lfHalfX * lfHalfX + lfHalfY * lfHalfY + 2.0f * lfFatness * (lfHalfX + lfHalfY)) * 0.33333334f + lfHalfFatnessSquared);  // 0x820065E0

    // The box, its six faces, and its edges and corners.
    return 8.0f * lfHalfX * lfHalfY * lfHalfZ   // 0x82004C88
         + lfFatness * (8.0f * (lfHalfX * lfHalfY + lfHalfY * lfHalfZ + lfHalfZ * lfHalfX)   // 0x82004C88
                        + 6.2831855f * lfFatness * (lfHalfX + lfHalfY + lfHalfZ + 0.6666667f * lfFatness));   // 0x82001C94, 0x8200AECC
}

} // namespace physics
} // namespace rw
