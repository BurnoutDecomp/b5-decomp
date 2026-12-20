#pragma once

// CgsGraphics::DefaultValues (DWARF CgsDefaultValues.h:31..:53): the value a vertex member of each type takes when none is
// given. LegacySrc gives the initialisers. The four vector objects are filled at start-up in every including unity (ARTIST
// 0x82C4C4C0, 0x82C4C4F0, 0x82C4C528, 0x82C4C560). The fpu vectors (:42..:53) wait for their SDK types.

#include "types.hpp"
#include "rw/core/base/detail/hosttype.h"                    // rw::RGBA
#include "SDKs/EATech/include/cmn/renderengine/types.h"      // renderengine::RGBA32
#include "rw/math/vpu/types.h"

namespace CgsGraphics
{
namespace DefaultValues
{
    static const u32 mkDefault_uint32_t = 0;
    static const s32 mkDefault_int32_t  = 0;
    static const f32 mkDefault_float_t  = 0.0f;
    static const f64 mkDefault_double_t = 0.0;
    static const rw::RGBA               mkDefault_rw_RGBA             = rw::RGBA(0, 0, 0, 0);
    static const renderengine::RGBA32   mkDefault_rw_RGBA32           = renderengine::RGBA32(0.0f, 0.0f, 0.0f, 0.0f);
    static const rw::math::vpu::Vector2 mkDefault_rw_math_vpu_Vector2 = rw::math::vpu::Vector2(0.0f, 0.0f);
    static const rw::math::vpu::Vector3 mkDefault_rw_math_vpu_Vector3 = rw::math::vpu::Vector3(0.0f, 0.0f, 0.0f);
    static const rw::math::vpu::Vector4 mkDefault_rw_math_vpu_Vector4 = rw::math::vpu::Vector4(0.0f, 0.0f, 0.0f, 0.0f);
}
}
