#pragma once

#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic.h"
#include "SDKs/EATech/include/rw/math/vpu/maskscalar.h"

namespace rw { namespace math { namespace vpu {
// DecFIGS mask2.h:26 / :35..:56: a two-lane bit mask held in one register. Declared members are the ones ARTIST
// VehiclePhysics::HandleWheelPairFriction 0x825FB458 uses.
class __declspec(passinreg) Mask2
{
public:
    typedef const Mask2 InParam;
    Mask2();
    explicit Mask2(VectorIntrinsicInParam value);
    Mask2(bool x, bool y);
    MaskScalar GetX() const;
    MaskScalar GetY() const;
public:
    VectorIntrinsic mV;
};
}}}

#include "SDKs/EATech/include/rw/math/vpu/detail/mask2_type_inline.h"
