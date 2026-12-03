#pragma once

// rwmath 1.02.00 rw/math/vpu/trig.h: the VecFloat trigonometry. Only ACos is declared here; it is the one
// operation ARTIST shows reaching the platform maths library straight from the vector register
// (BrnDirector::Camera::BehaviourFailsafe::Update 0x822297E8). The body is in detail/trig_operation_inline.h.
// DecFIGS DWARF: vpu/detail/ps3/ppu/trig_operation_inline.h:48 `extern VecFloat ACos(VecFloat)`.

#include "SDKs/EATech/include/rw/math/vpu/vec_float.h"

namespace rw
{
namespace math
{
namespace vpu
{
    __forceinline VecFloat ACos(VecFloat::InParam a);
}
}
}

#include "SDKs/EATech/include/rw/math/vpu/detail/trig_operation_inline.h"
