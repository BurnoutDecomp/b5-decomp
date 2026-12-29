#pragma once

// RenderWare rwmath scalar (FPU) Vector2Template operations (EARenderWare rwmath 1.02.00,
// include/rw/math/fpu/vector2_operation.h; DecFIGS DWARF dwarfdump/SDKs/EATech/include/rw/math/fpu/
// vector2_operation.h). Only the forms the game's call sites use are reconstructed; they are
// templates, so nothing is emitted unless a caller instantiates them. The type itself lives in
// GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h (mX/mY behind X()/Y()).
//
// Evidence for the inlined shape: DecFIGS BrnAI::AStar::EuclideanDistance (PS3 0xA260C0) builds
// `lPosition0 - lPosition1` in a stack temporary and calls Magnitude<float>(Vector2Template<float>
// const&); ARTIST 0x8276E0D8 inlines both (fsubs x, fsubs y, fmuls y*y, fmadds x*x+.., fsqrts).

#include "rw/math/fpu/scalar_operation.h"
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"

namespace rw
{
namespace math
{
namespace fpu
{
    // vector2_operation.h:47 (DWARF) -- lane-wise in-place sum. RenderEmboss 0x827FE050's second pass moves each vertex's
    // position by one constant pair with it (DWARF call list `operator+=<float>`).
    template <class T>
    inline Vector2Template<T>& operator+=(Vector2Template<T>& a, const Vector2Template<T>& b)
    {
        a.Set(a.x + b.x, a.y + b.y);
        return a;
    }

    // vector2_operation.h:62 (DWARF) -- lane-wise in-place product with another pair. CrashNavIconRenderer::RenderRoadSign
    // 0x82463E78 scales each corner by KV_DEVICE_SPACE_NORMALISER with it (DWARF call list `operator*=<float>`).
    template <class T>
    inline Vector2Template<T>& operator*=(Vector2Template<T>& a, const Vector2Template<T>& b)
    {
        a.Set(a.x * b.x, a.y * b.y);
        return a;
    }

    // vector2_operation.h:118 (DWARF) -- lane-wise sum. TextRenderer::RenderBorder 0x827FE730 / RenderDropShadow
    // 0x827FD968 build each shifted corner with it (DWARF call lists `operator+<float>`).
    template <class T>
    inline Vector2Template<T> operator+(const Vector2Template<T>& a, const Vector2Template<T>& b)
    {
        Vector2Template<T> r(a.X() + b.X(), a.Y() + b.Y());
        return r;
    }

    // vector2_operation.h:83 (DWARF) -- lane-wise scale by one float. TextRenderer::RenderStringInternal 0x827FF670 scales the font's
    // UV size by the font height with it (DWARF call list `operator*<float>`).
    template <class T>
    inline Vector2Template<T> operator*(const Vector2Template<T>& a, const T& lScale)
    {
        Vector2Template<T> r(a.x * lScale, a.y * lScale);
        return r;
    }

    // vector2_operation.h:97 (DWARF) -- lane-wise product of two pairs, the first by value. AStar::EuclideanDistanceXBiased /
    // YBiased scale the difference by (bias, 1) and (1, bias) with it (DWARF call lists `operator*<float>`; the PS3 line table
    // puts the multiply on :99, ARTIST 0x8276E100 / 0x8276E138).
    template <class T>
    inline Vector2Template<T> operator*(Vector2Template<T> a, const Vector2Template<T>& b)
    {
        Vector2Template<T> r(a.x * b.x, a.y * b.y);
        return r;
    }

    // vector2_operation.h (DWARF) -- both lanes equal. BrnAI::AStar::Compute compares a portal's position with the best node's
    // (PS3 BrnAStar.cpp:347 calls operator==<float>; ARTIST 0x82774E50..0x82774E74 inlines it, x first).
    template <class T>
    inline bool operator==(const Vector2Template<T>& a, const Vector2Template<T>& b)
    {
        return (a.x == b.x) && (a.y == b.y);
    }

    // vector2_operation.h:136 (DWARF :139) -- lane-wise difference.
    template <class T>
    inline Vector2Template<T> operator-(const Vector2Template<T>& a, const Vector2Template<T>& b)
    {
        Vector2Template<T> r(a.X() - b.X(), a.Y() - b.Y());
        return r;
    }

    // vector2_operation.h:176 -- Sqrt(x*x + y*y).
    template <class T>
    inline T Magnitude(const Vector2Template<T>& vec)
    {
        return Sqrt(vec.X() * vec.X() + vec.Y() * vec.Y());
    }

    // DecFIGS constants_operation.h: the float pair of zeros and of ones (RenderTrafficCar's glass UV scales, 0x82729768 and 0x8272A6A8).
    // DWARF vector2_operation.h:270 and :317, written like the Vector3 forms.
    template <class T>
    inline T MagnitudeRecip(const Vector2Template<T>& vec)
    {
        return static_cast<T>(1) / Sqrt(vec.X() * vec.X() + vec.Y() * vec.Y());
    }

    template <class T>
    inline Vector2Template<T> Mult(const Vector2Template<T>& vec, T scalar)
    {
        const Vector2Template<T> r(vec.X() * scalar, vec.Y() * scalar);
        return r;
    }

    template <class T>
    inline Vector2Template<T> Normalize(const Vector2Template<T>& vec)
    {
        const Vector2Template<T> r(Mult(vec, MagnitudeRecip(vec)));
        return r;
    }

    template <class T>
    inline T Dot(const Vector2Template<T>& a, const Vector2Template<T>& b)
    {
        return a.X() * b.X() + a.Y() * b.Y();
    }

    // DWARF fpu/constants_operation.h: `GetVector2_ZeroTemplate<float>` (:132) and `GetVector2_OneTemplate<float>`, which
    // the PS3 calls in RenderRaceCar (:3428) and RenderTrafficCar (:14936) through the two plain functions.
    template <class T>
    inline Vector2Template<T> GetVector2_ZeroTemplate() { return Vector2Template<T>(static_cast<T>(0), static_cast<T>(0)); }
    template <class T>
    inline Vector2Template<T> GetVector2_OneTemplate() { return Vector2Template<T>(static_cast<T>(1), static_cast<T>(1)); }

    inline Vector2Template<float> GetVector2_Zero() { return GetVector2_ZeroTemplate<float>(); }
    inline Vector2Template<float> GetVector2_One() { return GetVector2_OneTemplate<float>(); }
}
}
}
