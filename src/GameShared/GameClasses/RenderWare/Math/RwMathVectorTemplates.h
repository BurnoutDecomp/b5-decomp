#pragma once
#include <cmath>

// The single-precision LANE (vpu) vocabulary, for Matrix44Template's widening constructor from
// rw::math::vpu::Matrix44 (DWARF matrix44.h:111). vendor/renderware/include is on every
// translation unit's include path and rw/math/vpu/types.h is a leaf header (no further includes).
#include "rw/math/vpu/types.h"
#include "rw/math/fpu/scalar_operation.h"   // IsValid(float), for IsValid(Vector3Template)

namespace rw { namespace math { namespace fpu {
template <typename Type>
class Vector3Template;

template <typename Type>
bool IsValid(const Vector3Template<Type>& lrVector);

// rw::math::fpu::Vector2Template as DWARF declares it (SDKs/EATech/include/rw/math/fpu/vector2.h): the two lanes are
// the PUBLIC members `x` / `y` (:119 / :120; the tree had them private as mX / mY behind X() / Y(), which made every
// Graphics user keep a `{x, y}` fork of the type: CgsGraphics::Vector2, retired with this header change), and the
// lane accessors and setters :82..:115. No vtable; layout x@+0, y@+4.
template <typename Type>
class Vector2Template
{
public:
    // vector2.h:71 -- the empty default constructor: the lanes stay uninitialised (BrnAI::AStarNode and
    // RouteMapModule's AStar embed the type without any per-lane init; the nodes are built lazily by
    // AStarNodePool::NewNode).
    Vector2Template() {}
    // vector2.h:38/:44 -- the same-type copy constructor; vector2.h:59 -- the two-lane constructor (the two stfs).
    Vector2Template(const Vector2Template& lrOther) : x(lrOther.x), y(lrOther.y) {}
    Vector2Template(Type lX, Type lY) : x(lX), y(lY) {}

    // vector2.h:75 declares the copy assignment: a lane-by-lane copy, which ARTIST does through the FPU
    // (ActiveRaceCar::RenderParams::SetCrackedGlassScaleFactorsN 0x822B83EC..0x822B8400, lfs/stfs per lane; the
    // implicit operator copies words).
    Vector2Template& operator=(const Vector2Template& lrOther)
    {
        x = lrOther.x;
        y = lrOther.y;
        return *this;
    }

    // vector2.h:82..:99 -- the lane setters.
    void Set(Type lX, Type lY) { x = lX; y = lY; }
    void SetComponent(int liIndex, Type lValue) { (&x)[liIndex] = lValue; }
    void SetX(Type lX) { x = lX; }
    void SetY(Type lY) { y = lY; }
    void SetZero() { Set(static_cast<Type>(0.0f), static_cast<Type>(0.0f)); }

    // vector2.h:101..:115 -- the lane readers (direct loads of the two leading lanes, lfs 0(rN) / 4(rN)).
    const Type& GetX() const { return x; }
    const Type& GetY() const { return y; }
    Type& GetX() { return x; }
    Type& GetY() { return y; }

    const Type& X() const { return x; }
    const Type& Y() const { return y; }
    Type& X() { return x; }
    Type& Y() { return y; }

    Type& GetComponent(int liIndex) { return (&x)[liIndex]; }
    const Type& GetComponent(int liIndex) const { return (&x)[liIndex]; }

    Type& operator[](int liIndex) { return (&x)[liIndex]; }
    const Type& operator[](int liIndex) const { return (&x)[liIndex]; }

public:
    Type x;   // vector2.h:119
    Type y;   // vector2.h:120
};

template <typename Type>
class Vector3Template
{
public:
    // DecFIGS vector3.h:38/45; preserve the genuine scalar copy operation.
    Vector3Template(const Vector3Template& lrOther)
        : mX(lrOther.mX), mY(lrOther.mY), mZ(lrOther.mZ) {}
    // DecFIGS vector3.h:52, the SIMD vector's lanes widened (ARTIST Camera::LookAt 0x827F9544..0x827F957C: three lfs per vector).
    explicit Vector3Template(const rw::math::vpu::Vector3& lrVector)
        : mX(lrVector.GetX().GetFloat()), mY(lrVector.GetY().GetFloat()), mZ(lrVector.GetZ().GetFloat()) {}
    Vector3Template(Type lX, Type lY, Type lZ) : mX(lX), mY(lY), mZ(lZ) {}

    // DecFIGS fpu/vector3.h:69 declares the copy assignment (the dump prints the <double> instance of the same
    // template): a lane-by-lane copy through the FPU, like Vector2Template's above and this type's scalar copy
    // constructor. World's JumpStateMachine::OnDetermineNextState call list names
    // rw::math::fpu::Vector3Template<float>::operator= (the assignment of LionEffect's velocity).
    Vector3Template& operator=(const Vector3Template& lrOther)
    {
        mX = lrOther.mX;
        mY = lrOther.mY;
        mZ = lrOther.mZ;
        return *this;
    }

    // Additive grow (StreetManager keystone, wave B): a trivial default ctor so the
    // type can be a value member of a Construct()-initialised aggregate
    // (BrnGameState::StreetManager embeds four Vector3Template<float> at X360
    // +0x1D40..+0x1D6F; BrnGameState::SectionWalkData embeds two). The X360 runs no
    // per-lane init on those embeds (StreetManager::Construct calls SetZero
    // explicitly), so uninitialised lanes are faithful. Layout unchanged
    // (mX@+0, mY@+4, mZ@+8; no vtable).
    Vector3Template() {}

    // Additive grow (StreetManager keystone, wave B): component readers on the
    // Vector2Template precedent above, plus the SetZero the DecFIGS DWARF attests
    // (StreetManager::Construct hint calls rw::math::fpu::Vector3Template<float>::
    // SetZero four times) and a whole-vector setter for the X360's three-lane
    // stfs store idiom. Layout unchanged.
    const Type& X() const { return mX; }
    const Type& Y() const { return mY; }
    const Type& Z() const { return mZ; }
    // DecFIGS vector3.h:108-110. The debug UI binds these mutable scalar lanes
    // by address; references preserve the three-float member layout.
    Type& X() { return mX; }
    Type& Y() { return mY; }
    Type& Z() { return mZ; }
    // DecFIGS fpu/vector3.h:44..71 (SetX/SetY/SetZ, const and non-const GetX/GetY/GetZ).
    void SetX(Type lX) { mX = lX; }
    void SetY(Type lY) { mY = lY; }
    void SetZ(Type lZ) { mZ = lZ; }
    const Type& GetX() const { return mX; }
    const Type& GetY() const { return mY; }
    const Type& GetZ() const { return mZ; }
    Type& GetX() { return mX; }
    Type& GetY() { return mY; }
    Type& GetZ() { return mZ; }
    void Set(Type lX, Type lY, Type lZ) { mX = lX; mY = lY; mZ = lZ; }
    void SetZero() { mX = static_cast<Type>(0); mY = static_cast<Type>(0); mZ = static_cast<Type>(0); }

private:
    Type mX;
    Type mY;
    Type mZ;

    // Additive grow (Im2dTransform keystone group): by-name access to the three
    // lanes for the @0x8231A5C8 self-equality validity test; layout unchanged.
    friend bool IsValid<Type>(const Vector3Template<Type>& lrVector);
};

template <typename Type>
class Vector4Template
{
public:
    // DWARF vector4.h:58 -- the four-lane constructor (defined here: the boost-bar TU's
    // KV4_FPU_BOOSTBAR_RECT static is built through it, and a declaration-only template
    // member has no other TU to live in).
    Vector4Template(Type lX, Type lY, Type lZ, Type lW) : mX(lX), mY(lY), mZ(lZ), mW(lW) {}

    // Additive grow (post-fx reprojection wave). The DecFIGS DWARF for this type
    // (dwarfdump/SDKs/EATech/include/rw/math/fpu/vector4.h) declares a default constructor
    // (vector4.h:57), `void Set(Type,Type,Type,Type)` (vector4.h:103) and the per-lane readers;
    // Matrix44Template below embeds four of these BY VALUE, and BrnPostFxShader::Render's
    // reprojection block builds its two constant screen-space matrices with Set. The reader
    // spelling follows this file's own Vector2Template/Vector3Template precedent above.
    // Layout unchanged (mX@+0, mY@+8, mZ@+16, mW@+24 for Type == double; no vtable).
    Vector4Template() {}
    // DWARF vector4.h:47 -- the same-type copy constructor, lane by lane (ARTIST's RoadSign copy constructor
    // 0x8244BAD8 copies the two Vector4 rows with lfs / stfs per lane, the implicit copy would move words).
    Vector4Template(const Vector4Template& lrOther) : mX(lrOther.mX), mY(lrOther.mY), mZ(lrOther.mZ), mW(lrOther.mW) {}
    // DWARF vector4.h:57 -- a three-lane vector and its w lane.
    Vector4Template(const Vector3Template<Type>& lrOther, Type lW) : mX(lrOther.X()), mY(lrOther.Y()), mZ(lrOther.Z()), mW(lW) {}
    // DWARF vector4.h:94 -- the explicit lane-wise copy assignment.
    Vector4Template& operator=(const Vector4Template& lrOther) { mX = lrOther.mX; mY = lrOther.mY; mZ = lrOther.mZ; mW = lrOther.mW; return *this; }
    void Set(Type lX, Type lY, Type lZ, Type lW) { mX = lX; mY = lY; mZ = lZ; mW = lW; }
    void SetX(Type lX) { mX = lX; }
    void SetY(Type lY) { mY = lY; }
    void SetZ(Type lZ) { mZ = lZ; }
    void SetW(Type lW) { mW = lW; }
    Type X() const { return mX; }
    Type Y() const { return mY; }
    Type Z() const { return mZ; }
    Type W() const { return mW; }

    // DWARF vector4.h:141 / :142 -- the lane by index.
    Type& operator[](int liIndex) { return (&mX)[liIndex]; }
    const Type& operator[](int liIndex) const { return (&mX)[liIndex]; }

private:
    Type mX;
    Type mY;
    Type mZ;
    Type mW;
};

// DWARF vector4.h:159/:160 -- the double-precision spellings the fpu matrix family returns.
typedef Vector4Template<double> Vector4_64;
typedef Vector4Template<double> Vector4U_64;

// rw::math::fpu::Matrix33Template as DWARF declares it (SDKs/EATech/include/rw/math/fpu/matrix33.h:16): three Vector3Template rows
// (:272..:274) behind the row accessors. ARTIST's Mult<float> 0x823C24F0 reads the nine lanes at +0x00..+0x20 of each operand.
template <typename Type>
class Matrix33Template
{
public:
    // matrix33.h:88 -- the lanes stay uninitialised.
    Matrix33Template() {}
    // matrix33.h:55
    Matrix33Template(const Matrix33Template& lrOther) : xAxis(lrOther.xAxis), yAxis(lrOther.yAxis), zAxis(lrOther.zAxis) {}
    // matrix33.h:93
    Matrix33Template(Type lXX, Type lXY, Type lXZ, Type lYX, Type lYY, Type lYZ, Type lZX, Type lZY, Type lZZ)
        : xAxis(lXX, lXY, lXZ), yAxis(lYX, lYY, lYZ), zAxis(lZX, lZY, lZZ) {}
    // matrix33.h:109
    Matrix33Template(const Vector3Template<Type>& lrX, const Vector3Template<Type>& lrY, const Vector3Template<Type>& lrZ)
        : xAxis(lrX), yAxis(lrY), zAxis(lrZ) {}

    Matrix33Template& operator=(const Matrix33Template& lrOther)
    {
        xAxis = lrOther.xAxis;
        yAxis = lrOther.yAxis;
        zAxis = lrOther.zAxis;
        return *this;
    }

    // matrix33.h:185..:191 -- the rows.
    Vector3Template<Type>& GetX() { return xAxis; }
    Vector3Template<Type>& GetY() { return yAxis; }
    Vector3Template<Type>& GetZ() { return zAxis; }
    const Vector3Template<Type>& GetX() const { return xAxis; }
    const Vector3Template<Type>& GetY() const { return yAxis; }
    const Vector3Template<Type>& GetZ() const { return zAxis; }
    // matrix33.h:265..:267
    void SetX(const Vector3Template<Type>& lrX) { xAxis = lrX; }
    void SetY(const Vector3Template<Type>& lrY) { yAxis = lrY; }
    void SetZ(const Vector3Template<Type>& lrZ) { zAxis = lrZ; }

private:
    Vector3Template<Type> xAxis;
    Vector3Template<Type> yAxis;
    Vector3Template<Type> zAxis;
};

// X360 0x8231A5C8: rw::math::fpu::IsValid<float>(Vector3Template<float> const&). rwmath 1.02.00
// fpu/vector3_operation.h:370 `return (IsValid(v.x) && IsValid(v.y) && IsValid(v.z));`: ARTIST
// materialises each lane's IsNaN bool (li 1 ; fcmpu f0,f0 ; bne ; li 0 ; clrlwi ; cmplwi) and
// short-circuits to the false sink the moment a lane fails.
template <typename Type>
inline bool IsValid(const Vector3Template<Type>& lrVector)
{
    return (IsValid(lrVector.mX) && IsValid(lrVector.mY) && IsValid(lrVector.mZ));
}

// DWARF fpu/matrix33_operation.h:701 IsValid<float>(const Matrix33Template<float>&): the three rows, short-circuited.
template <typename Type>
inline bool IsValid(const Matrix33Template<Type>& lrMatrix)
{
    return (IsValid(lrMatrix.GetX()) && IsValid(lrMatrix.GetY()) && IsValid(lrMatrix.GetZ()));
}

// DWARF fpu/matrix33_operation.h:72, ARTIST 0x823C24F0: the row-major product.
template <typename Type>
inline Matrix33Template<Type> Mult(const Matrix33Template<Type>& lLhs,
                                   const Matrix33Template<Type>& lRhs)
{
    return Matrix33Template<Type>(
        lLhs.GetX().GetX() * lRhs.GetX().GetX() + lLhs.GetX().GetY() * lRhs.GetY().GetX() + lLhs.GetX().GetZ() * lRhs.GetZ().GetX(),
        lLhs.GetX().GetX() * lRhs.GetX().GetY() + lLhs.GetX().GetY() * lRhs.GetY().GetY() + lLhs.GetX().GetZ() * lRhs.GetZ().GetY(),
        lLhs.GetX().GetX() * lRhs.GetX().GetZ() + lLhs.GetX().GetY() * lRhs.GetY().GetZ() + lLhs.GetX().GetZ() * lRhs.GetZ().GetZ(),
        lLhs.GetY().GetX() * lRhs.GetX().GetX() + lLhs.GetY().GetY() * lRhs.GetY().GetX() + lLhs.GetY().GetZ() * lRhs.GetZ().GetX(),
        lLhs.GetY().GetX() * lRhs.GetX().GetY() + lLhs.GetY().GetY() * lRhs.GetY().GetY() + lLhs.GetY().GetZ() * lRhs.GetZ().GetY(),
        lLhs.GetY().GetX() * lRhs.GetX().GetZ() + lLhs.GetY().GetY() * lRhs.GetY().GetZ() + lLhs.GetY().GetZ() * lRhs.GetZ().GetZ(),
        lLhs.GetZ().GetX() * lRhs.GetX().GetX() + lLhs.GetZ().GetY() * lRhs.GetY().GetX() + lLhs.GetZ().GetZ() * lRhs.GetZ().GetX(),
        lLhs.GetZ().GetX() * lRhs.GetX().GetY() + lLhs.GetZ().GetY() * lRhs.GetY().GetY() + lLhs.GetZ().GetZ() * lRhs.GetZ().GetY(),
        lLhs.GetZ().GetX() * lRhs.GetX().GetZ() + lLhs.GetZ().GetY() * lRhs.GetY().GetZ() + lLhs.GetZ().GetZ() * lRhs.GetZ().GetZ());
}

// DWARF fpu/matrix33_operation.h:1228
template <typename Type>
inline Matrix33Template<Type> operator*(const Matrix33Template<Type>& lLhs, const Matrix33Template<Type>& lRhs)
{
    return Mult(lLhs, lRhs);
}

// ==================================================================================================
// ADDITIVE GROW (post-fx step-6 "producers" wave): rw::math::fpu::Matrix44Template and its
// operation vocabulary -- the SCALAR, DOUBLE-PRECISION 4x4 family.
//
// WHY IT LANDS HERE AND NOT IN A NEW FILE. The DWARF homes this type in
// dwarfdump/SDKs/EATech/include/rw/math/fpu/matrix44.h (members `Vector4Template<double> xAxis /
// yAxis / zAxis / wAxis`, matrix44.h:331-334) and its free functions in
// .../fpu/matrix44_operation.h. This tree already homes the WHOLE rw::math::fpu template family in
// THIS header -- Vector2Template / Vector3Template / Vector4Template / Matrix33Template and
// fpu::Mult(Matrix33Template) are all above -- so adding a second home would be the fork
// AGENTS.md forbids. When an SDKs/EATech/include/rw/math/fpu/ mirror is created, this block moves
// there whole; nothing here is Burnout-specific.
//
// THE ONE ATTESTED CONSUMER is BrnPostFxShader::Render @0x82408F08, whose camera-reprojection
// block calls, out of line and by these exact mangled names:
//   rw::math::fpu::Inverse<double>(const Matrix44Template<double>&, double&)   @0x82405210
//   rw::math::fpu::Mult<double>(const Matrix44Template<double>&, const Matrix44Template<double>&)
//                                                                             @0x82405690
//   rw::math::fpu::Subtract<double>(const Matrix44Template<double>&, const Matrix44Template<double>&)
//                                                                             @0x82405780
//   rw::math::fpu::Mult<double>(const Matrix44Template<double>&, double)      @0x824058A0
// (the four `bl` targets at 0x82409468 / 0x82409478 / 0x8240956C / 0x824095BC / 0x824095CC).
//
// CONVENTION: row-major, ROW-VECTOR. `Mult(a, b)` is `a * b`, i.e. "apply a, then b" -- pinned by
// the call chain itself, which composes lScreenToProjection * lInverseCurrentWVP (screen -> clip ->
// world) and then * (prevWVP * lProjectionToScreen) (world -> clip -> screen).
// ==================================================================================================

// DWARF matrix44.h:17/331-334. Four Vector4Template rows.
template <typename Type>
struct Matrix44Template
{
    Matrix44Template() {}
    // DWARF matrix44.h:84 declares the copy constructor and :143 operator= for Matrix44Template<double>
    // (user-declared, member-wise over the four rows). ARTIST's Camera::Camera 0x823C51D0 copies the
    // double matrices through it.
    Matrix44Template(const Matrix44Template& lrOther)
        : xAxis(lrOther.xAxis), yAxis(lrOther.yAxis), zAxis(lrOther.zAxis), wAxis(lrOther.wAxis) {}
    Matrix44Template& operator=(const Matrix44Template& lrOther)
    {
        xAxis = lrOther.xAxis;
        yAxis = lrOther.yAxis;
        zAxis = lrOther.zAxis;
        wAxis = lrOther.wAxis;
        return *this;
    }
    Matrix44Template(const Vector4Template<Type>& lX, const Vector4Template<Type>& lY,
                     const Vector4Template<Type>& lZ, const Vector4Template<Type>& lW)
        : xAxis(lX), yAxis(lY), zAxis(lZ), wAxis(lW) {}

    // DWARF matrix44.h:111 -- the widening constructor from the 128-bit-lane single-precision
    // rw::math::vpu::Matrix44. The X360 open-codes it as sixteen `lfs`/`stfd` pairs at the one
    // call site (0x824092FC.. and 0x8240948C..), which is exactly this element-by-element widen.
    explicit Matrix44Template(const rw::math::vpu::Matrix44& lrMatrix)
    {
        xAxis.Set(static_cast<Type>(lrMatrix.xAxis.X().GetFloat()), static_cast<Type>(lrMatrix.xAxis.Y().GetFloat()),
                  static_cast<Type>(lrMatrix.xAxis.Z().GetFloat()), static_cast<Type>(lrMatrix.xAxis.W().GetFloat()));
        yAxis.Set(static_cast<Type>(lrMatrix.yAxis.X().GetFloat()), static_cast<Type>(lrMatrix.yAxis.Y().GetFloat()),
                  static_cast<Type>(lrMatrix.yAxis.Z().GetFloat()), static_cast<Type>(lrMatrix.yAxis.W().GetFloat()));
        zAxis.Set(static_cast<Type>(lrMatrix.zAxis.X().GetFloat()), static_cast<Type>(lrMatrix.zAxis.Y().GetFloat()),
                  static_cast<Type>(lrMatrix.zAxis.Z().GetFloat()), static_cast<Type>(lrMatrix.zAxis.W().GetFloat()));
        wAxis.Set(static_cast<Type>(lrMatrix.wAxis.X().GetFloat()), static_cast<Type>(lrMatrix.wAxis.Y().GetFloat()),
                  static_cast<Type>(lrMatrix.wAxis.Z().GetFloat()), static_cast<Type>(lrMatrix.wAxis.W().GetFloat()));
    }

    // DWARF matrix44.h:161 / :210 / :252-267 / :183.
    void SetIdentity()
    {
        const Type lfZero = static_cast<Type>(0);
        const Type lfOne  = static_cast<Type>(1);
        xAxis.Set(lfOne,  lfZero, lfZero, lfZero);
        yAxis.Set(lfZero, lfOne,  lfZero, lfZero);
        zAxis.Set(lfZero, lfZero, lfOne,  lfZero);
        wAxis.Set(lfZero, lfZero, lfZero, lfOne);
    }

    const Vector4Template<Type>& GetRow(int liRow) const
    {
        return (liRow == 0) ? xAxis : (liRow == 1) ? yAxis : (liRow == 2) ? zAxis : wAxis;
    }
    Type GetElem(int liRow, int liColumn) const
    {
        const Vector4Template<Type>& lrRow = GetRow(liRow);
        return (liColumn == 0) ? lrRow.X() : (liColumn == 1) ? lrRow.Y()
             : (liColumn == 2) ? lrRow.Z() : lrRow.W();
    }

    // The four COLUMN readers (matrix44.h:252/257/262/267). BrnPostFxShader::Render narrows
    // columns 0, 1 and 3 of the refined velocity matrix into BlurMatrixX / BlurMatrixY /
    // BlurMatrixW -- the shader's per-pixel dot is `dot((u, v, depth, 1), column)`, which is why
    // the CPU hands it COLUMNS of a row-vector matrix and not rows.
    Vector4Template<Type> GetXColumn() const
    { Vector4Template<Type> lR; lR.Set(xAxis.X(), yAxis.X(), zAxis.X(), wAxis.X()); return lR; }
    Vector4Template<Type> GetYColumn() const
    { Vector4Template<Type> lR; lR.Set(xAxis.Y(), yAxis.Y(), zAxis.Y(), wAxis.Y()); return lR; }
    Vector4Template<Type> GetZColumn() const
    { Vector4Template<Type> lR; lR.Set(xAxis.Z(), yAxis.Z(), zAxis.Z(), wAxis.Z()); return lR; }
    Vector4Template<Type> GetWColumn() const
    { Vector4Template<Type> lR; lR.Set(xAxis.W(), yAxis.W(), zAxis.W(), wAxis.W()); return lR; }

    // DWARF matrix44.h:227..:230 -- the rows.
    const Vector4Template<Type>& GetX() const { return xAxis; }
    const Vector4Template<Type>& GetY() const { return yAxis; }
    const Vector4Template<Type>& GetZ() const { return zAxis; }
    const Vector4Template<Type>& GetW() const { return wAxis; }

    // DWARF matrix44.h:272 / :280 / :288 / :296 -- the four column writers.
    void SetXColumn(const Vector4Template<Type>& lrColumn)
    { xAxis.SetX(lrColumn.X()); yAxis.SetX(lrColumn.Y()); zAxis.SetX(lrColumn.Z()); wAxis.SetX(lrColumn.W()); }
    void SetYColumn(const Vector4Template<Type>& lrColumn)
    { xAxis.SetY(lrColumn.X()); yAxis.SetY(lrColumn.Y()); zAxis.SetY(lrColumn.Z()); wAxis.SetY(lrColumn.W()); }
    void SetZColumn(const Vector4Template<Type>& lrColumn)
    { xAxis.SetZ(lrColumn.X()); yAxis.SetZ(lrColumn.Y()); zAxis.SetZ(lrColumn.Z()); wAxis.SetZ(lrColumn.W()); }
    void SetWColumn(const Vector4Template<Type>& lrColumn)
    { xAxis.SetW(lrColumn.X()); yAxis.SetW(lrColumn.Y()); zAxis.SetW(lrColumn.Z()); wAxis.SetW(lrColumn.W()); }

    Vector4Template<Type> xAxis;   // DWARF matrix44.h:331
    Vector4Template<Type> yAxis;   // DWARF matrix44.h:332
    Vector4Template<Type> zAxis;   // DWARF matrix44.h:333
    Vector4Template<Type> wAxis;   // DWARF matrix44.h:334
};

// DWARF matrix44.h:339.
typedef Matrix44Template<double> Matrix44_64;

// FLAG (home): GetMatrix44_IdentityTemplate / GetMatrix44_64_Identity are DWARF-homed in
// rw/math/fpu/constants_operation.h (:336 / :1086), which has no mirror in this tree. They sit
// here with the type they return rather than in a third file; move them with the block above the
// day a constants_operation.h mirror lands. BrnPostFxShader::Render calls
// GetMatrix44_64_Identity twice (the DWARF hint listing for that function names it twice), which
// is why the two screen-space constant matrices below start from the identity and overwrite only
// three rows each -- their zero/one off-diagonals are the identity's, not separate stores.
template <typename Type>
inline Matrix44Template<Type> GetMatrix44_IdentityTemplate()
{
    Matrix44Template<Type> lResult;
    lResult.SetIdentity();
    return lResult;
}
inline Matrix44_64 GetMatrix44_64_Identity() { return GetMatrix44_IdentityTemplate<double>(); }

// DWARF constants_operation.h:297 / :1071 -- the unit w axis.
template <typename Type>
inline Vector4Template<Type> GetVector4_WAxisTemplate()
{
    return Vector4Template<Type>(static_cast<Type>(0), static_cast<Type>(0), static_cast<Type>(0), static_cast<Type>(1));
}
inline Vector4Template<double> GetVector4_64_WAxis() { return GetVector4_WAxisTemplate<double>(); }

// Mult(a, b) == a * b, row-vector convention: out.row_i = sum_k a[i][k] * b.row_k.
template <typename Type>
inline Matrix44Template<Type> Mult(const Matrix44Template<Type>& lLhs,
                                   const Matrix44Template<Type>& lRhs)
{
    Matrix44Template<Type> lResult;
    for (int liRow = 0; liRow < 4; ++liRow)
    {
        const Vector4Template<Type>& lrSource = lLhs.GetRow(liRow);
        Vector4Template<Type> lRow;
        lRow.Set(lrSource.X() * lRhs.xAxis.X() + lrSource.Y() * lRhs.yAxis.X()
               + lrSource.Z() * lRhs.zAxis.X() + lrSource.W() * lRhs.wAxis.X(),
                 lrSource.X() * lRhs.xAxis.Y() + lrSource.Y() * lRhs.yAxis.Y()
               + lrSource.Z() * lRhs.zAxis.Y() + lrSource.W() * lRhs.wAxis.Y(),
                 lrSource.X() * lRhs.xAxis.Z() + lrSource.Y() * lRhs.yAxis.Z()
               + lrSource.Z() * lRhs.zAxis.Z() + lrSource.W() * lRhs.wAxis.Z(),
                 lrSource.X() * lRhs.xAxis.W() + lrSource.Y() * lRhs.yAxis.W()
               + lrSource.Z() * lRhs.zAxis.W() + lrSource.W() * lRhs.wAxis.W());
        switch (liRow)
        {
        case 0:  lResult.xAxis = lRow; break;
        case 1:  lResult.yAxis = lRow; break;
        case 2:  lResult.zAxis = lRow; break;
        default: lResult.wAxis = lRow; break;
        }
    }
    return lResult;
}
template <typename Type>
inline Matrix44Template<Type> operator*(const Matrix44Template<Type>& lLhs,
                                        const Matrix44Template<Type>& lRhs)
{
    return Mult(lLhs, lRhs);
}

// Mult(m, scalar) -- every element scaled. BrnPostFxShader::Render uses it on the identity to
// build `I * lScreenToVelocity.wAxis.W()`.
template <typename Type>
inline Matrix44Template<Type> Mult(const Matrix44Template<Type>& lrMatrix, Type lfScalar)
{
    Matrix44Template<Type> lResult;
    lResult.xAxis.Set(lrMatrix.xAxis.X() * lfScalar, lrMatrix.xAxis.Y() * lfScalar,
                      lrMatrix.xAxis.Z() * lfScalar, lrMatrix.xAxis.W() * lfScalar);
    lResult.yAxis.Set(lrMatrix.yAxis.X() * lfScalar, lrMatrix.yAxis.Y() * lfScalar,
                      lrMatrix.yAxis.Z() * lfScalar, lrMatrix.yAxis.W() * lfScalar);
    lResult.zAxis.Set(lrMatrix.zAxis.X() * lfScalar, lrMatrix.zAxis.Y() * lfScalar,
                      lrMatrix.zAxis.Z() * lfScalar, lrMatrix.zAxis.W() * lfScalar);
    lResult.wAxis.Set(lrMatrix.wAxis.X() * lfScalar, lrMatrix.wAxis.Y() * lfScalar,
                      lrMatrix.wAxis.Z() * lfScalar, lrMatrix.wAxis.W() * lfScalar);
    return lResult;
}
template <typename Type>
inline Matrix44Template<Type> operator*(const Matrix44Template<Type>& lrMatrix, Type lfScalar)
{
    return Mult(lrMatrix, lfScalar);
}

// Subtract(a, b) -- element-wise a - b.
template <typename Type>
inline Matrix44Template<Type> Subtract(const Matrix44Template<Type>& lLhs,
                                       const Matrix44Template<Type>& lRhs)
{
    Matrix44Template<Type> lResult;
    lResult.xAxis.Set(lLhs.xAxis.X() - lRhs.xAxis.X(), lLhs.xAxis.Y() - lRhs.xAxis.Y(),
                      lLhs.xAxis.Z() - lRhs.xAxis.Z(), lLhs.xAxis.W() - lRhs.xAxis.W());
    lResult.yAxis.Set(lLhs.yAxis.X() - lRhs.yAxis.X(), lLhs.yAxis.Y() - lRhs.yAxis.Y(),
                      lLhs.yAxis.Z() - lRhs.yAxis.Z(), lLhs.yAxis.W() - lRhs.yAxis.W());
    lResult.zAxis.Set(lLhs.zAxis.X() - lRhs.zAxis.X(), lLhs.zAxis.Y() - lRhs.zAxis.Y(),
                      lLhs.zAxis.Z() - lRhs.zAxis.Z(), lLhs.zAxis.W() - lRhs.zAxis.W());
    lResult.wAxis.Set(lLhs.wAxis.X() - lRhs.wAxis.X(), lLhs.wAxis.Y() - lRhs.wAxis.Y(),
                      lLhs.wAxis.Z() - lRhs.wAxis.Z(), lLhs.wAxis.W() - lRhs.wAxis.W());
    return lResult;
}
template <typename Type>
inline Matrix44Template<Type> operator-(const Matrix44Template<Type>& lLhs,
                                        const Matrix44Template<Type>& lRhs)
{
    return Subtract(lLhs, lRhs);
}

// Determinant / Inverse -- the GENERAL 4x4 (no affine or orthonormal fast path: the matrices this
// family inverts are full world-view-PROJECTION matrices, whose fourth column is not (0,0,0,1)).
// Inverse returns adj(m)/det and publishes the determinant through lrDeterminant, which is the
// same shape the single-precision sibling rw::math::vpu::Inverse @0x825B2628 already carries in
// vendor/renderware/include/rw/math/vpu/matrix44_operation.h.
//
// ZERO-DETERMINANT GUARD: the X360 fpu::Inverse<double> @0x82405210 compares the determinant against
// dbl_82001CA8 (0.0) and returns the ZERO matrix on a singular input (rung-7 verifier corrected the
// earlier "divides unconditionally" reading here); reproduced below. The vpu single-precision Inverse
// (MotionBlurState::Update's four inverses) has no such test on the console and keeps none.
template <typename Type>
inline Matrix44Template<Type> Inverse(const Matrix44Template<Type>& lrMatrix, Type& lrDeterminant)
{
    Type laE[16];
    for (int liRow = 0; liRow < 4; ++liRow)
    {
        for (int liColumn = 0; liColumn < 4; ++liColumn)
        {
            laE[liRow * 4 + liColumn] = lrMatrix.GetElem(liRow, liColumn);
        }
    }

    Type laAdj[16];
    laAdj[0]  =  laE[5]*laE[10]*laE[15] - laE[5]*laE[11]*laE[14] - laE[9]*laE[6]*laE[15]
               + laE[9]*laE[7]*laE[14]  + laE[13]*laE[6]*laE[11] - laE[13]*laE[7]*laE[10];
    laAdj[4]  = -laE[4]*laE[10]*laE[15] + laE[4]*laE[11]*laE[14] + laE[8]*laE[6]*laE[15]
               - laE[8]*laE[7]*laE[14]  - laE[12]*laE[6]*laE[11] + laE[12]*laE[7]*laE[10];
    laAdj[8]  =  laE[4]*laE[9]*laE[15]  - laE[4]*laE[11]*laE[13] - laE[8]*laE[5]*laE[15]
               + laE[8]*laE[7]*laE[13]  + laE[12]*laE[5]*laE[11] - laE[12]*laE[7]*laE[9];
    laAdj[12] = -laE[4]*laE[9]*laE[14]  + laE[4]*laE[10]*laE[13] + laE[8]*laE[5]*laE[14]
               - laE[8]*laE[6]*laE[13]  - laE[12]*laE[5]*laE[10] + laE[12]*laE[6]*laE[9];
    laAdj[1]  = -laE[1]*laE[10]*laE[15] + laE[1]*laE[11]*laE[14] + laE[9]*laE[2]*laE[15]
               - laE[9]*laE[3]*laE[14]  - laE[13]*laE[2]*laE[11] + laE[13]*laE[3]*laE[10];
    laAdj[5]  =  laE[0]*laE[10]*laE[15] - laE[0]*laE[11]*laE[14] - laE[8]*laE[2]*laE[15]
               + laE[8]*laE[3]*laE[14]  + laE[12]*laE[2]*laE[11] - laE[12]*laE[3]*laE[10];
    laAdj[9]  = -laE[0]*laE[9]*laE[15]  + laE[0]*laE[11]*laE[13] + laE[8]*laE[1]*laE[15]
               - laE[8]*laE[3]*laE[13]  - laE[12]*laE[1]*laE[11] + laE[12]*laE[3]*laE[9];
    laAdj[13] =  laE[0]*laE[9]*laE[14]  - laE[0]*laE[10]*laE[13] - laE[8]*laE[1]*laE[14]
               + laE[8]*laE[2]*laE[13]  + laE[12]*laE[1]*laE[10] - laE[12]*laE[2]*laE[9];
    laAdj[2]  =  laE[1]*laE[6]*laE[15]  - laE[1]*laE[7]*laE[14]  - laE[5]*laE[2]*laE[15]
               + laE[5]*laE[3]*laE[14]  + laE[13]*laE[2]*laE[7]  - laE[13]*laE[3]*laE[6];
    laAdj[6]  = -laE[0]*laE[6]*laE[15]  + laE[0]*laE[7]*laE[14]  + laE[4]*laE[2]*laE[15]
               - laE[4]*laE[3]*laE[14]  - laE[12]*laE[2]*laE[7]  + laE[12]*laE[3]*laE[6];
    laAdj[10] =  laE[0]*laE[5]*laE[15]  - laE[0]*laE[7]*laE[13]  - laE[4]*laE[1]*laE[15]
               + laE[4]*laE[3]*laE[13]  + laE[12]*laE[1]*laE[7]  - laE[12]*laE[3]*laE[5];
    laAdj[14] = -laE[0]*laE[5]*laE[14]  + laE[0]*laE[6]*laE[13]  + laE[4]*laE[1]*laE[14]
               - laE[4]*laE[2]*laE[13]  - laE[12]*laE[1]*laE[6]  + laE[12]*laE[2]*laE[5];
    laAdj[3]  = -laE[1]*laE[6]*laE[11]  + laE[1]*laE[7]*laE[10]  + laE[5]*laE[2]*laE[11]
               - laE[5]*laE[3]*laE[10]  - laE[9]*laE[2]*laE[7]   + laE[9]*laE[3]*laE[6];
    laAdj[7]  =  laE[0]*laE[6]*laE[11]  - laE[0]*laE[7]*laE[10]  - laE[4]*laE[2]*laE[11]
               + laE[4]*laE[3]*laE[10]  + laE[8]*laE[2]*laE[7]   - laE[8]*laE[3]*laE[6];
    laAdj[11] = -laE[0]*laE[5]*laE[11]  + laE[0]*laE[7]*laE[9]   + laE[4]*laE[1]*laE[11]
               - laE[4]*laE[3]*laE[9]   - laE[8]*laE[1]*laE[7]   + laE[8]*laE[3]*laE[5];
    laAdj[15] =  laE[0]*laE[5]*laE[10]  - laE[0]*laE[6]*laE[9]   - laE[4]*laE[1]*laE[10]
               + laE[4]*laE[2]*laE[9]   + laE[8]*laE[1]*laE[6]   - laE[8]*laE[2]*laE[5];

    const Type lfDeterminant = laE[0]*laAdj[0] + laE[1]*laAdj[4] + laE[2]*laAdj[8] + laE[3]*laAdj[12];
    lrDeterminant = lfDeterminant;

    // THE CONSOLE'S ZERO-DETERMINANT GUARD (rung-7 verifier): rw::math::fpu::Inverse<double> @0x82405210 does
    // `fcmpu f1, dbl_82001CA8 (0.0)` / `bne 0x824052A0` and on a SINGULAR input returns the ZERO matrix
    // (sixteen `stfd` of 0.0) instead of dividing -- the earlier note here that "the console has no guard"
    // was wrong. Without it a singular WVP (a garbage or degenerate view) would put NaN into
    // BlurMatrixX/Y/W and from there into a tex2Dgrad gradient.
    Matrix44Template<Type> lResult;
    if (lfDeterminant == static_cast<Type>(0))
    {
        lResult.xAxis.Set(0, 0, 0, 0);
        lResult.yAxis.Set(0, 0, 0, 0);
        lResult.zAxis.Set(0, 0, 0, 0);
        lResult.wAxis.Set(0, 0, 0, 0);
        return lResult;
    }

    const Type lfInverseDeterminant = static_cast<Type>(1) / lfDeterminant;
    lResult.xAxis.Set(laAdj[0]  * lfInverseDeterminant, laAdj[1]  * lfInverseDeterminant,
                      laAdj[2]  * lfInverseDeterminant, laAdj[3]  * lfInverseDeterminant);
    lResult.yAxis.Set(laAdj[4]  * lfInverseDeterminant, laAdj[5]  * lfInverseDeterminant,
                      laAdj[6]  * lfInverseDeterminant, laAdj[7]  * lfInverseDeterminant);
    lResult.zAxis.Set(laAdj[8]  * lfInverseDeterminant, laAdj[9]  * lfInverseDeterminant,
                      laAdj[10] * lfInverseDeterminant, laAdj[11] * lfInverseDeterminant);
    lResult.wAxis.Set(laAdj[12] * lfInverseDeterminant, laAdj[13] * lfInverseDeterminant,
                      laAdj[14] * lfInverseDeterminant, laAdj[15] * lfInverseDeterminant);
    return lResult;
}

// DWARF matrix44_operation.h:35 -- the determinant-discarding overload. No X360 call site in the
// post-fx path uses it; declared because the DWARF does and because it is the natural spelling.
template <typename Type>
inline Matrix44Template<Type> Inverse(const Matrix44Template<Type>& lrMatrix)
{
    Type lfDeterminant = static_cast<Type>(0);
    return Inverse(lrMatrix, lfDeterminant);
}

// DWARF matrix44_operation.h:8.
template <typename Type>
inline Type Determinant(const Matrix44Template<Type>& lrMatrix)
{
    Type lfDeterminant = static_cast<Type>(0);
    Inverse(lrMatrix, lfDeterminant);
    return lfDeterminant;
}
} } }

namespace rw { namespace math { namespace fpu {
// ARTIST 0x8231A570 and rwmath 1.02.00 fpu/vector3_operation.h:169.
template<typename Type>
inline bool IsSimilar(const Vector3Template<Type>& a, const Vector3Template<Type>& b, Type tolerance)
{
    return std::fabs(a.X() - b.X()) <= tolerance
        && std::fabs(a.Y() - b.Y()) <= tolerance
        && std::fabs(a.Z() - b.Z()) <= tolerance;
}
// ARTIST 0x8231A638.
template<typename Type>
inline bool IsZero(const Vector3Template<Type>& v, Type tolerance)
{
    if (v.X() > tolerance || !(v.X() >= -tolerance)) return false;
    if (v.Y() > tolerance || !(v.Y() >= -tolerance)) return false;
    return !(v.Z() > tolerance) && v.Z() >= -tolerance;
}


// ARTIST 0x8231A638 and rwmath 1.02.00 fpu/vector3_operation.h:376.
template<>
inline bool IsZero<float>(const Vector3Template<float>& v, float tolerance)
{
    return IsZero(v.X(), tolerance) && IsZero(v.Y(), tolerance) && IsZero(v.Z(), tolerance);
}
} } }
