#pragma once

// rwmath 1.02.00 rw/math/fpu/quatpos.h: a scalar quaternion and position. DecFIGS DWARF
// (dwarfdump/SDKs/EATech/include/rw/math/fpu/quatpos.h) gives the two public members (:116 quat, :117 pos: seven floats,
// 0x1C bytes) and the members below with their lines.

#include "rw/math/fpu/quaternion.h"
#include "rw/math/fpu/vector3_operation.h"                    // Vector3Template
#include "SDKs/EATech/include/rw/math/vpu/quatpos.h"          // rw::math::vpu::QuatPos

namespace rw
{
namespace math
{
namespace fpu
{
    template <class T>
    class QuatPosTemplate
    {
    public:
        // :50
        explicit QuatPosTemplate(const vpu::QuatPos& v)
            : quat(v.quat)
            , pos(static_cast<T>(v.pos.GetX()), static_cast<T>(v.pos.GetY()), static_cast<T>(v.pos.GetZ()))
        {
        }
        QuatPosTemplate() {}                                                                               // :52
        QuatPosTemplate(const QuaternionTemplate<T>& q, const Vector3Template<T>& p) : quat(q), pos(p) {}  // :56
        QuatPosTemplate(T quatX, T quatY, T quatZ, T quatW, T posX, T posY, T posZ)                        // :62
            : quat(quatX, quatY, quatZ, quatW), pos(posX, posY, posZ)
        {
        }

        void Set(T quatX, T quatY, T quatZ, T quatW, T posX, T posY, T posZ)                               // :74
        {
            quat.Set(quatX, quatY, quatZ, quatW);
            pos.Set(posX, posY, posZ);
        }
        void SetQuaternion(const QuaternionTemplate<T>& q) { quat = q; }                                   // :80
        void SetPos(const Vector3Template<T>& v) { pos = v; }                                              // :85

        QuaternionTemplate<T>& GetQuaternion() { return quat; }                                            // :94
        const QuaternionTemplate<T>& GetQuaternion() const { return quat; }                                // :99
        Vector3Template<T> GetPos() { return pos; }                                                        // :104, by value
        const Vector3Template<T> GetPos() const { return pos; }                                            // :109, by value

        QuaternionTemplate<T> quat;   // :116
        Vector3Template<T> pos;       // :117
    };

    typedef QuatPosTemplate<float> QuatPos;   // :121
}
}
}
