#pragma once

// BrnPhysicsRWTypeData.h (DWARF SharedClasses/Physics). Grown by need: the joint displacement default below; the RW type records
// and the two swing / twist limits (:193/:194) wait for a user.

#include "types.hpp"
#include "rw/math/vpu/types.h"

namespace BrnPhysics
{
namespace RWPhysicsTypeData
{
    // DWARF :192, LegacySrc gives the value. ARTIST 0x82C5B598 stores 1000.0f (0x82009E10) in x/y/z and integer 0 in w.
    static const rw::math::vpu::Vector3 K_DEFAULT_JOINT_DISPLACEMENT_LIMIT(1000.0f, 1000.0f, 1000.0f);
}
}
