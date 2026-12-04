#pragma once

// CgsNumeric's VPU constant set (DWARF CgsVPUConstantInitializers.h:55..:77). The constants are
// namespace-scope `const VectorIntrinsic` objects printed without `extern` (internal linkage), so
// every includer carries its own copies and their start-up initializers: ARTIST's physics unity
// holds the eleven in this order at 0x82C5BD38..0x82C5BFA8, each a call to CreateIntegerVector /
// CreateFloatVector stored to its .data slot (KVF_EPSILON 0x82FB80B0, KVF_QUARTER 0x82FB80C0, the
// slots Engine::Update loads at 0x825CBE0C / 0x825CE89C). The float arguments are the .rdata words
// those initializers load (0x8208F5F8 57.29578, 0x8208F5F4 0.017453292, 0x82004F64 90.0,
// 0x820025FC 180.0, 0x82058984 270.0, 0x8208F5FC pi, 0x82001C94 2 pi, 0x8208F620 2^-23,
// 0x8208F834 0.25).

#include "types.hpp"
#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic.h"
#include "SDKs/EATech/include/rw/math/vpu/vec_float.h"

namespace CgsNumeric
{
    typedef rw::math::vpu::VectorIntrinsic VectorIntrinsic;

    // DWARF CgsVPUConstantInitializers.cpp:39 / :59 / :79 / :94 / :119 / :145.
    VectorIntrinsic CreateIntegerVector(u32 luX, u32 luY, u32 luZ, u32 luW);
    VectorIntrinsic CreateFloatVector(f32 lfX, f32 lfY, f32 lfZ, f32 lfW);
    VectorIntrinsic CreateFloatVector(f32 lfValue);
    VectorIntrinsic CreateIntegerVector(u32 luValue);
    VectorIntrinsic CreatePermuteVector(u32 lu0, u32 lu1, u32 lu2, u32 lu3, u32 lu4, u32 lu5, u32 lu6, u32 lu7,
                                        u32 lu8, u32 lu9, u32 lu10, u32 lu11, u32 lu12, u32 lu13, u32 lu14, u32 lu15);
    VectorIntrinsic CreateSwizzlePermuteVector(u32 luX, u32 luY, u32 luZ, u32 luW);

    const VectorIntrinsic KV_FALSE_TRUE_TRUE_TRUE = CreateIntegerVector(0, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF);   // h:55
    const VectorIntrinsic KV_TRUE_FALSE_TRUE_TRUE = CreateIntegerVector(0xFFFFFFFF, 0, 0xFFFFFFFF, 0xFFFFFFFF);   // h:56

    const VectorIntrinsic KVF_RADIANS_TO_DEGREES = CreateFloatVector(57.2957795f);    // h:58
    const VectorIntrinsic KVF_DEGREES_TO_RADIANS = CreateFloatVector(0.0174532925f);  // h:59
    const VectorIntrinsic KVF_90                 = CreateFloatVector(90.0f);          // h:60
    const VectorIntrinsic KVF_180                = CreateFloatVector(180.0f);         // h:61
    const VectorIntrinsic KVF_270                = CreateFloatVector(270.0f);         // h:62
    const VectorIntrinsic KVF_PI                 = CreateFloatVector(3.14159265f);    // h:63
    const VectorIntrinsic KVF_2PI                = CreateFloatVector(6.28318531f);    // h:64
    const VectorIntrinsic KVF_EPSILON            = CreateFloatVector(1.192092896e-07f);   // h:65
    const VectorIntrinsic KVF_QUARTER            = CreateFloatVector(0.25f);          // h:67

    // DWARF h:69 / :71 / :72 / :77: the VecFloat views of the constants above.
    inline rw::math::vpu::VecFloat GetVecFloat_Quarter()          { return rw::math::vpu::VecFloat(KVF_QUARTER); }
    inline rw::math::vpu::VecFloat GetVecFloat_DegreesToRadians() { return rw::math::vpu::VecFloat(KVF_DEGREES_TO_RADIANS); }
    inline rw::math::vpu::VecFloat GetVecFloat_90()               { return rw::math::vpu::VecFloat(KVF_90); }
    inline rw::math::vpu::VecFloat GetVecFloat_Epsilon()          { return rw::math::vpu::VecFloat(KVF_EPSILON); }
}
