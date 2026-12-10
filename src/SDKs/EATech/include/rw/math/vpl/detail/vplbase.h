#pragma once

// rwmath vpl layer: DecFIGS SDKs/EATech/include/rw/math/vpl/detail/vplbase.h:65 opens `namespace rw::math::vpl`, and :66 / :67
// bring the register type and its by-value parameter type in from vpu (`using vpu::detail::VectorIntrinsicUnion::VectorIntrinsic`,
// `using vpu::MaskScalar::MaskScalar::VectorIntrinsicInParam`; the tree keeps the Xenon `__vector4` typedefs in
// vpu/vector_intrinsic.h). The vpl functions are the thin register-level layer under the vpu classes: one VMX instruction or a
// short fixed sequence each, always inlined (DWARF vec_operation_inline.h and the xenon platform file).

#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic.h"

namespace rw
{
namespace math
{
namespace vpl
{
    using vpu::VectorIntrinsic;
    using vpu::VectorIntrinsicInParam;
}
}
}
