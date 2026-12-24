#pragma once

// rwmath 1.02.00 rw/math/fpu/quaternion_operation.h, the forms the replay quantiser calls. ARTIST inlines them in
// BrnReplays::QuantisedQuatPos: Magnitude and IsSimilar in Pack 0x82657C70..0x82657CC0 (named by its assert text, 0x8209EA80),
// the clamp and the comparison in ValidateQuatPos 0x82657B98..0x82657C10.

#include "rw/math/fpu/quaternion.h"
#include "rw/math/fpu/scalar_operation.h"   // Clamp, Sqrt

namespace rw
{
namespace math
{
namespace fpu
{
    template <class T>
    inline T Magnitude(const QuaternionTemplate<T>& q)
    {
        return Sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    }

    template <class T>
    inline QuaternionTemplate<T> Clamp(const QuaternionTemplate<T>& q, const QuaternionTemplate<T>& lo, const QuaternionTemplate<T>& hi)
    {
        return QuaternionTemplate<T>(Clamp(q.x, lo.x, hi.x), Clamp(q.y, lo.y, hi.y), Clamp(q.z, lo.z, hi.z), Clamp(q.w, lo.w, hi.w));
    }

    template <class T>
    inline bool operator==(const QuaternionTemplate<T>& a, const QuaternionTemplate<T>& b)
    {
        return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w;
    }

    template <class T>
    inline bool operator!=(const QuaternionTemplate<T>& a, const QuaternionTemplate<T>& b)
    {
        return a.x != b.x || a.y != b.y || a.z != b.z || a.w != b.w;
    }
}
}
}
