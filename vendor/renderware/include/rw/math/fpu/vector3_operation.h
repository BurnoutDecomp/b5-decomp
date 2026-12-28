#pragma once

// RenderWare rwmath scalar (FPU) Vector3Template operations (EARenderWare rwmath 1.02.00,
// include/rw/math/fpu/vector3_operation.h; DecFIGS DWARF dwarfdump/SDKs/EATech/include/rw/math/fpu/
// vector3_operation.h). Only the forms the game's call sites use are reconstructed, as templates (nothing
// is emitted unless a caller instantiates them), beside vector2_operation.h. The type itself lives in
// GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h.
//
// DWARF lines (vector3_operation.h): MagnitudeSquared :155, Magnitude :180, MagnitudeRecip :192, Dot :198
// (IsSimilar :172, IsValid :421 are the vector forms; IsValid is in RwMathVectorTemplates.h).
//
// Evidence for the inlined shape: BrnSkyDomeManager::RaySphereDistance 0x823FD468 (DWARF call list
// Magnitude<float>, IsSimilar, Dot<float> x2, Sqrt<float>) inlines every one as scalar float math: the
// magnitude is `fmuls y*y ; fmadds x*x + t ; fmadds z*z + t ; fsqrts` (0x823FD490..0x823FD4A8), the two dots
// `fmuls y*y' ; fmadds x*x' + t ; fmadds z*z' + t` (0x823FD4FC..0x823FD528): the left-associated
// `x*x' + y*y' + z*z'` with the XDK's fused contraction.

#include "rw/math/fpu/scalar_operation.h"
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"

namespace rw
{
namespace math
{
namespace fpu
{
    // DWARF rw::math::fpu::operator-<float>(const Vector3Template<float> &, const Vector3Template<float> &): the lane differences
    // (ARTIST SoundWorldScene::QuerySoundMap 0x826D1A2C..0x826D1A38).
    template <class T>
    inline Vector3Template<T> operator-(const Vector3Template<T>& a, const Vector3Template<T>& b)
    {
        const Vector3Template<T> r(a.x - b.x, a.y - b.y, a.z - b.z);
        return r;
    }

    // DWARF's function lists of the units never show a lane accessor behind one of these operations, so they read the public lanes
    // (ARTIST Mult<float> 0x82459E90 and Camera::LookAt 0x827F9510 need it). MagnitudeRecip, Mult and Dot keep the accessors: with
    // the lanes StreetManager::FindUpcomingStreetsByRecursiveWalking 0x8234E8C8 differs in one operand order (0x8234EBD0).

    // vector3_operation.h:119 (DWARF) -- lane-wise sum. CrashNavIconRenderer::RotatateRect 0x8245DD28 moves each rotated
    // corner back to the rectangle's centre with it (0x8245DDF0..0x8245DE28).
    template <class T>
    inline Vector3Template<T> operator+(const Vector3Template<T>& a, const Vector3Template<T>& b)
    {
        return Vector3Template<T>(a.x + b.x, a.y + b.y, a.z + b.z);
    }

    // vector3_operation.h:48 -- the lane sums, through Set (PS3 vector3.h:88).
    template <class T>
    inline Vector3Template<T>& operator+=(Vector3Template<T>& a, const Vector3Template<T>& b)
    {
        a.Set(a.x + b.x, a.y + b.y, a.z + b.z);
        return a;
    }

    // vector3_operation.h:99 -- the scaled lanes (ARTIST TriangleCollisionDebugComponent::TestPolySoupBoxCollision 0x828C0400..0x828C0408).
    template <class T>
    inline Vector3Template<T>& operator*=(Vector3Template<T>& vec, const T& scalar)
    {
        vec.Set(vec.x * scalar, vec.y * scalar, vec.z * scalar);
        return vec;
    }

    template <class T>
    inline Vector3Template<T> operator*(const Vector3Template<T>& vec, const T& scalar)
    {
        Vector3Template<T> r(vec.x * scalar, vec.y * scalar, vec.z * scalar);
        return r;
    }

    // :104, local r (:106)
    template <class T>
    inline Vector3Template<T> operator*(const T& scalar, const Vector3Template<T>& vec)
    {
        Vector3Template<T> r(scalar * vec.x, scalar * vec.y, scalar * vec.z);
        return r;
    }

    // vector3_operation.h:155 -- x*x + y*y + z*z.
    template <class T>
    inline T MagnitudeSquared(const Vector3Template<T>& vec)
    {
        return vec.x * vec.x + vec.y * vec.y + vec.z * vec.z;
    }

    // vector3_operation.h:180 -- Sqrt of the squared length (the fsqrts DWARF's call list names as Sqrt<float>).
    template <class T>
    inline T Magnitude(const Vector3Template<T>& vec)
    {
        return Sqrt(vec.x * vec.x + vec.y * vec.y + vec.z * vec.z);
    }

    // vector3_operation.h:192 -- one over the length.
    template <class T>
    inline T MagnitudeRecip(const Vector3Template<T>& vec)
    {
        return static_cast<T>(1) / Sqrt(vec.X() * vec.X() + vec.Y() * vec.Y() + vec.Z() * vec.Z());
    }

    // vector3_operation.h:206 -- the cross product (ARTIST CgsGraphics::Camera::LookAt 0x827F95A8..0x827F95BC).
    template <class T>
    inline void Cross(const Vector3Template<T>& v0, const Vector3Template<T>& v1, Vector3Template<T>& r)
    {
        r = Vector3Template<T>(v0.y * v1.z - v0.z * v1.y, v0.z * v1.x - v0.x * v1.z, v0.x * v1.y - v0.y * v1.x);
    }
    template <class T>
    inline Vector3Template<T> Cross(const Vector3Template<T>& a, const Vector3Template<T>& b)
    {
        const Vector3Template<T> r(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
        return r;
    }

    // vector3_operation.h:276 -- each lane scaled.
    template <class T>
    inline Vector3Template<T> Mult(const Vector3Template<T>& vec, T scale)
    {
        const Vector3Template<T> r(vec.X() * scale, vec.Y() * scale, vec.Z() * scale);
        return r;
    }

    // vector3_operation.h:323 -- Mult by MagnitudeRecip (ARTIST 0x827F9580..0x827F95A4).
    template <class T>
    inline Vector3Template<T> Normalize(const Vector3Template<T>& vec)
    {
        const Vector3Template<T> r(Mult(vec, MagnitudeRecip(vec)));
        return r;
    }

    // vector3_operation.h:198 -- the dot product x*x' + y*y' + z*z'.
    template <class T>
    inline T Dot(const Vector3Template<T>& a, const Vector3Template<T>& b)
    {
        return a.X() * b.X() + a.Y() * b.Y() + a.Z() * b.Z();
    }

    // The per-lane clamp and the exact comparison (fpu/vector3_operation.h in the SDK). ARTIST inlines both in
    // BrnReplays::QuantisedQuatPos::ValidateQuatPos 0x82657ACC..0x82657B5C: the three clamps first, then the three fcmpu.
    template <class T>
    inline Vector3Template<T> Clamp(const Vector3Template<T>& v, const Vector3Template<T>& lo, const Vector3Template<T>& hi)
    {
        return Vector3Template<T>(Clamp(v.x, lo.x, hi.x), Clamp(v.y, lo.y, hi.y), Clamp(v.z, lo.z, hi.z));
    }

    template <class T>
    inline bool operator==(const Vector3Template<T>& a, const Vector3Template<T>& b)
    {
        return a.x == b.x && a.y == b.y && a.z == b.z;
    }

    template <class T>
    inline bool operator!=(const Vector3Template<T>& a, const Vector3Template<T>& b)
    {
        return a.x != b.x || a.y != b.y || a.z != b.z;
    }
}
}
}
