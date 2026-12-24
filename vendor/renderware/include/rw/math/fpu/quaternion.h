#pragma once

// rwmath 1.02.00 rw/math/fpu/quaternion.h: the scalar quaternion. DecFIGS DWARF
// (dwarfdump/SDKs/EATech/include/rw/math/fpu/quaternion.h) gives the four public lanes x / y / z / w (:127..:130, +0..+0xC)
// and the members below with their lines (the dump prints the <double> instance of the template).

#include "rw/math/vpu/types.h"   // rw::math::vpu::Quaternion

namespace rw
{
namespace math
{
namespace fpu
{
    template <class T>
    class QuaternionTemplate
    {
    public:
        // :44, a lane-by-lane copy through the FPU, like Vector3Template's.
        QuaternionTemplate(const QuaternionTemplate& v) : x(v.x), y(v.y), z(v.z), w(v.w) {}
        // :52. ARTIST reads the four lanes from the stored register (TrafficEntitySerialiser::WriteAsQuatPos
        // 0x82658D24..0x82658D48: lfs / stfs per lane).
        explicit QuaternionTemplate(const vpu::Quaternion& v)
            : x(static_cast<T>(v.GetX())), y(static_cast<T>(v.GetY())), z(static_cast<T>(v.GetZ())), w(static_cast<T>(v.GetW())) {}
        QuaternionTemplate(T _x, T _y, T _z, T _w) : x(_x), y(_y), z(_z), w(_w) {}   // :54
        QuaternionTemplate() {}                                                       // :70

        QuaternionTemplate& operator=(const QuaternionTemplate& v)                    // :74
        {
            x = v.x;
            y = v.y;
            z = v.z;
            w = v.w;
            return *this;
        }

        void Set(T _x, T _y, T _z, T _w) { x = _x; y = _y; z = _z; w = _w; }          // :83

        T GetX() const { return x; }                                                  // :102..:105
        T GetY() const { return y; }
        T GetZ() const { return z; }
        T GetW() const { return w; }
        T& GetX() { return x; }                                                       // :106..:109
        T& GetY() { return y; }
        T& GetZ() { return z; }
        T& GetW() { return w; }
        const T& X() const { return x; }                                              // :111..:114
        const T& Y() const { return y; }
        const T& Z() const { return z; }
        const T& W() const { return w; }
        T& X() { return x; }                                                          // :115..:118
        T& Y() { return y; }
        T& Z() { return z; }
        T& W() { return w; }

        T x;   // :127
        T y;   // :128
        T z;   // :129
        T w;   // :130
    };

    typedef QuaternionTemplate<float> Quaternion;   // :133
}
}
}
