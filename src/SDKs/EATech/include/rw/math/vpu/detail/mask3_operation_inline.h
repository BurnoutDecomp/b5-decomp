#pragma once

#include "SDKs/EATech/include/rw/math/vpu/mask3.h"

namespace rw { namespace math { namespace vpu {
// The bit-wise mask operations, the Mask4 set (mask4_operation_inline.h:22 / :29 / :36; DecFIGS's
// mask3_operation_inline.h places CompAllTrue at :73, the same slot as Mask4's, so the file has the same
// layout). Preserve every mask bit; numeric floating-point operations do not define this interface.
inline Mask3 Not(Mask3::InParam value)
{ return Mask3(__vnor(value.mV, value.mV)); }
inline Mask3 And(Mask3::InParam a, Mask3::InParam b)
{ return Mask3(__vand(a.mV, b.mV)); }
inline Mask3 Or(Mask3::InParam a, Mask3::InParam b)
{ return Mask3(__vor(a.mV, b.mV)); }
}}}
