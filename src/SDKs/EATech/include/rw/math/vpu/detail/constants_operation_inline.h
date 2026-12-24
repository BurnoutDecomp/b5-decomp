#pragma once

// rwmath 1.02.00 rw/math/vpu/detail/constants_operation_inline.h. DecFIGS DWARF places
// GetVecFloat_Zero at constants_operation_inline.h:110; the SDK body splats a zero word
// (vspltisw 0), as ARTIST's inlined copy shows (BrnTraffic ParamTransform::UpdateLerpedPosition
// 0x82712B58 `vspltisw v12,0` feeding the Max at 0x82712B78).

#include "SDKs/EATech/include/rw/math/vpu/vec_float.h"
#include "SDKs/EATech/include/rw/math/vpu/vector4.h"
#include "SDKs/EATech/include/rw/math/vpu/matrix33.h"

namespace rw
{
namespace math
{
namespace vpu
{
    inline VecFloat GetVecFloat_Zero()
    {
        return VecFloat(__vspltisw(0));
    }

    // LegacySrc constants_operation_inline.h:60 and ARTIST 825D6CE8/825D6CFC.
    inline VecFloat GetVecFloat_Half()
    {
        return VecFloat(__vcfsx(__vspltisw(1), 1));
    }

    // The one: vcfsx(vspltisw(1), 0), the vOne the SDK's own Reciprocal builds (scalar_operation_inline.h). ARTIST
    // VehicleAttribs::SetupAttribs 0x825F51E8 / 0x825F51F0 (vspltisw 1; vcfsx 0) and PropManager 0x825E35D8
    // (DWARF GetVecFloat_One).
    inline VecFloat GetVecFloat_One()
    {
        return VecFloat(__vcfsx(__vspltisw(1), 0));
    }

    // LegacySrc constants_operation_inline.h:70 (DecFIGS Engine::Update lists GetVecFloat_Two): vcfsx(vspltisw(2), 0),
    // ARTIST Engine::Update 0x825CB2B0 / 0x825CB2D4.
    inline VecFloat GetVecFloat_Two()
    {
        return VecFloat(__vcfsx(__vspltisw(2), 0));
    }

    // DecFIGS constants_operation_inline.h:38 declares GetVecFloat_NegativeOne beside GetVecFloat_One; the minus one is
    // built the same way from the other immediate splat: vcfsx(vspltisw(-1), 0). ARTIST
    // BrnGui::RoadRuleComponent::UpdateRoadSignDistances 0x8242FFE0 passes it as the left sign's offset (0x82430014:
    // vspltisw v0,-1; 0x82430028: vcfsx v2,v0,0), the right sign's +1 being GetVecFloat_One (0x82430000 / 0x8243000C).
    inline VecFloat GetVecFloat_NegativeOne()
    {
        return VecFloat(__vcfsx(__vspltisw(-1), 0));
    }

    // DecFIGS constants_operation_inline.h:143 / :148: the unit-axis registers. ARTIST FlaptRenderer::Construct 0x82472414 / 0x82472428
    // loads 0x82181510 and 0x82181500.
    inline Vector2 GetVector2_XAxis()
    {
        return Vector2(detail::gIVector);
    }

    inline Vector2 GetVector2_YAxis()
    {
        return Vector2(detail::gJVector);
    }

    // DecFIGS constants_operation_inline.h:184 (the SDK text, rwmath constants_operation_inline.h: `Vector4(vspltisw(0))`),
    // the zero register as GetVecFloat_Zero builds it. ARTIST BrnWorldModule::GenerateDispatchLists passes two of them
    // (0x827C9CF8, one vspltisw 0).
    inline Vector4 GetVector4_Zero()
    {
        return Vector4(__vspltisw(0));
    }

    // DecFIGS constants_operation_inline.h:227: the three rows from the zero register. ARTIST's start-up initializer of
    // BrnGui's gs33MaskAspectCorrectionMatrix 0x82C511F0 stores one vspltisw 0 three times.
    inline Matrix33 GetMatrix33_Zero()
    {
        return Matrix33(__vspltisw(0), __vspltisw(0), __vspltisw(0));
    }

    // DecFIGS constants_operation_inline.h:235 (the SDK's own body, rwmath 1.02.00 constants_operation_inline.h:180, always_inline):
    // the four unit-axis registers 0x82181500 / 0x82181510 / 0x82181520 / 0x82181530. ARTIST holds no out-of-line
    // copy: WorldModule::SetupShaderConstantsBeforeRendering 0x827D1410 inlines it five times.
    __forceinline Matrix44 GetMatrix44_Identity()
    {
        return Matrix44(detail::gIVector, detail::gJVector, detail::gKVector, detail::gLVector);
    }
}
}
}
