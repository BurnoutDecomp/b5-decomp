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
    // DecFIGS vpu/detail/ps3/ppu/trig_operation_inline.h:14 / :23 `extern VecFloat Cos(VecFloat)` / `Sin(VecFloat)`;
    // ARTIST PfxHelper::InitWeights_DirBlur9Quadratic calls XMVectorCos / XMVectorSin with the splatted angle (0x823F8CDC / 0x823F8CF8).
    __forceinline VecFloat Cos(VecFloat::InParam a);
    __forceinline VecFloat Sin(VecFloat::InParam a);
    // DecFIGS vpu/detail/ps3/ppu/trig_operation_inline.h:38 `extern VecFloat Tan(VecFloat)` and :53 `extern VecFloat
    // ATan(VecFloat)` (CgsGraphicsUnity.cpp:2948 / :3034). ARTIST CgsGraphics::Camera::SetFovHorizontal 0x821F13B0 branches
    // `bl XMVectorTan` (0x821F13F4, 0x821F1470) and `bl XMVectorATan` (0x821F1484) with the VecFloat already in v1.
    __forceinline VecFloat Tan(VecFloat::InParam a);
    __forceinline VecFloat ATan(VecFloat::InParam a);
    // DecFIGS vpu/detail/ps3/ppu/trig_operation_inline.h:58 `extern VecFloat ATan2(VecFloat, VecFloat)`; the body inlines
    // into ARTIST's callers around XMVectorATan 0x821F0A70 (see detail/trig_operation_inline.h).
    __forceinline VecFloat ATan2(VecFloat::InParam a, VecFloat::InParam b);
}
}
}

#include "SDKs/EATech/include/rw/math/vpu/detail/trig_operation_inline.h"
