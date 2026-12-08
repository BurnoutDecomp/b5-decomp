#pragma once

#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic.h"
#include "SDKs/EATech/include/rw/math/vpu/maskscalar.h"

namespace rw { namespace math { namespace vpu {
// DecFIGS mask3.h:25 / :34..:59: a distinct three-lane bit mask held in one register (`mV` is the only
// data member, :59). It is what Vector3's compares return (detail/vector3_operation_inline.h); its lanes
// are read back as MaskScalar splats (GetX / GetY / GetZ, mask3_type_inline.h:71 / :78 / :85) and written
// from a MaskScalar (SetX / SetY / SetZ, :92 / :97 / :102). The required raw value interface retains
// implicit self-copy, as Mask4 does.
//
// Declared members are the ones that have an ARTIST witness (the constructors DWARF declares at :37 / :38 /
// :46 / :47 / :48 take their bodies from the SDK text only, so they come with the first caller that shows
// the Xenon form): AxisAlignedBox::ContainsPoint 0x828AA398 builds, reads and writes a Mask3 through
// exactly this set.
class __declspec(passinreg) Mask3
{
public:
    typedef const Mask3 InParam;
    Mask3();
    explicit Mask3(VectorIntrinsicInParam value);
    MaskScalar GetX() const;
    MaskScalar GetY() const;
    MaskScalar GetZ() const;
    void SetX(MaskScalar::InParam value);
    void SetY(MaskScalar::InParam value);
    void SetZ(MaskScalar::InParam value);
    void SetTrue();
    void SetFalse();
public:
    VectorIntrinsic mV;
};
}}}

#include "SDKs/EATech/include/rw/math/vpu/detail/mask3_type_inline.h"
