#pragma once

// CgsGraphics::DefaultValues (DWARF CgsDefaultValues.h:31..:53): the value a vertex member of each type takes when none is
// given. The four vector objects are filled at start-up in every including unity (ARTIST 0x82C4C4C0, 0x82C4C4F0,
// 0x82C4C528, 0x82C4C560). The fpu vectors (:42..:53) wait for their SDK types.

#include "types.hpp"
#include "rw/core/base/detail/hosttype.h"                    // rw::RGBA
#include "SDKs/EATech/include/cmn/renderengine/types.h"      // renderengine::RGBA32
#include "rw/math/vpu/types.h"
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"   // rw::math::fpu::Vector2Template .. Vector4Template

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
    // DWARF :42 .. :53. The compiler folds these away except in a unit built without optimisation: ARTIST's polygon soup
    // tester job runs all of them (CRT slots 0x82CD3214 .. 0x82CD3240), through the constructors 0x821FB8D0 .. 0x821FB928.
    static const rw::math::fpu::Vector2Template<float> mkDefault_rw_math_fpu_Vector2_32 = rw::math::fpu::Vector2Template<float>(0.0f, 0.0f);
    static const rw::math::fpu::Vector3Template<float> mkDefault_rw_math_fpu_Vector3_32 = rw::math::fpu::Vector3Template<float>(0.0f, 0.0f, 0.0f);
    static const rw::math::fpu::Vector4Template<float> mkDefault_rw_math_fpu_Vector4_32 = rw::math::fpu::Vector4Template<float>(0.0f, 0.0f, 0.0f, 0.0f);
    static const rw::math::fpu::Vector2Template<float> mkDefault_rw_math_fpu_Vector2U_32 = rw::math::fpu::Vector2Template<float>(0.0f, 0.0f);
    static const rw::math::fpu::Vector3Template<float> mkDefault_rw_math_fpu_Vector3U_32 = rw::math::fpu::Vector3Template<float>(0.0f, 0.0f, 0.0f);
    static const rw::math::fpu::Vector4Template<float> mkDefault_rw_math_fpu_Vector4U_32 = rw::math::fpu::Vector4Template<float>(0.0f, 0.0f, 0.0f, 0.0f);
    static const rw::math::fpu::Vector2Template<double> mkDefault_rw_math_fpu_Vector2_64 = rw::math::fpu::Vector2Template<double>(0.0, 0.0);
    static const rw::math::fpu::Vector3Template<double> mkDefault_rw_math_fpu_Vector3_64 = rw::math::fpu::Vector3Template<double>(0.0, 0.0, 0.0);
    static const rw::math::fpu::Vector4Template<double> mkDefault_rw_math_fpu_Vector4_64 = rw::math::fpu::Vector4Template<double>(0.0, 0.0, 0.0, 0.0);
    static const rw::math::fpu::Vector2Template<double> mkDefault_rw_math_fpu_Vector2U_64 = rw::math::fpu::Vector2Template<double>(0.0, 0.0);
    static const rw::math::fpu::Vector3Template<double> mkDefault_rw_math_fpu_Vector3U_64 = rw::math::fpu::Vector3Template<double>(0.0, 0.0, 0.0);
    static const rw::math::fpu::Vector4Template<double> mkDefault_rw_math_fpu_Vector4U_64 = rw::math::fpu::Vector4Template<double>(0.0, 0.0, 0.0, 0.0);
}
}
