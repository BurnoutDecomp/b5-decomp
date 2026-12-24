#pragma once

// rwmath 1.02.00 rw/math/vpu/quatpos.h: a quaternion register and a position register. DecFIGS DWARF
// (dwarfdump/SDKs/EATech/include/rw/math/vpu/quatpos.h) gives the two public members (:85 quat, :86 pos) and the members
// below with their lines; the two constructor bodies are detail/quatpos_type_inline.h:35 / :41.

#include "rw/math/vpu/types.h"

namespace rw
{
namespace math
{
namespace vpu
{
    class CGS_ALIGN(16) QuatPos
    {
    public:
        typedef const QuatPos& InParam;

        QuatPos() {}                                                                        // :49
        QuatPos(const QuatPos& rhs) : quat(rhs.quat), pos(rhs.pos) {}                       // :50
        QuatPos(Quaternion::InParam q, Vector3::InParam p) : quat(q), pos(p) {}             // :51
        QuatPos(float quatX, float quatY, float quatZ, float quatW, float posX, float posY, float posZ)   // :53
            : quat(quatX, quatY, quatZ, quatW), pos(posX, posY, posZ)
        {
        }

        Quaternion& GetQuaternion() { return quat; }                                        // :77
        const Quaternion& GetQuaternion() const { return quat; }                            // :78
        Vector3& GetPos() { return pos; }                                                   // :80
        const Vector3& GetPos() const { return pos; }                                       // :81

        Quaternion quat;   // :85
        Vector3 pos;       // :86
    };
}
}
}

#include "SDKs/EATech/include/rw/math/vpu/detail/quatpos_operation_inline.h"
