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
    // PS3 keeps it out of line (the Vector2Template<float> constructor from vpu::Vector2, called at
    // BrnGameStateStreetManager.cpp:743); ARTIST reads both lanes back from the vector's slot (0x8234EBEC).
    explicit Vector2Template(const rw::math::vpu::Vector2& lrVector) : x(lrVector.GetX().GetFloat()), y(lrVector.GetY().GetFloat()) {}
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
    Type& GetComponent(int liIndex) { return (&mX)[liIndex]; }                // DWARF vector3.h:113
    const Type& GetComponent(int liIndex) const { return (&mX)[liIndex]; }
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
    // One lane per line (PS3 vector4.h:76..:79), no call: ARTIST emits BoostBarRenderer::CalculateShardVertices 0x8244B248 in the
    // second pass over its unit.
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
    // PS3 symbol Vector4Template<double>::Vector4Template(rw::math::vpu::Vector4 const&), which the matrix constructor calls per row.
    explicit Vector4Template(const rw::math::vpu::Vector4& lrVector)
        : mX(lrVector.X().GetFloat()), mY(lrVector.Y().GetFloat()), mZ(lrVector.Z().GetFloat()), mW(lrVector.W().GetFloat()) {}
    // DWARF vector4.h:94 -- the explicit lane-wise copy assignment.
    Vector4Template& operator=(const Vector4Template& lrOther) { mX = lrOther.mX; mY = lrOther.mY; mZ = lrOther.mZ; mW = lrOther.mW; return *this; }
    void Set(Type lX, Type lY, Type lZ, Type lW) { mX = lX; mY = lY; mZ = lZ; mW = lW; }
    void SetX(Type lX) { mX = lX; }
    void SetY(Type lY) { mY = lY; }
    void SetZ(Type lZ) { mZ = lZ; }
    void SetW(Type lW) { mW = lW; }
    // DWARF vector4.h:134 .. :137 -- the lane readers return references (ARTIST CrashNavIconRenderer::RotatateRect 0x8245DD28).
    const Type& X() const { return mX; }
    const Type& Y() const { return mY; }
    const Type& Z() const { return mZ; }
    const Type& W() const { return mW; }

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
    // matrix33.h:173 / :179 / :252 -- a row and an element by index.
    Vector3Template<Type>& GetRow(int liRow) { return (&xAxis)[liRow]; }
    const Vector3Template<Type>& GetRow(int liRow) const { return (&xAxis)[liRow]; }
    void SetElem(int liRow, int liColumn, Type lValue) { GetRow(liRow).GetComponent(liColumn) = lValue; }
    // matrix33.h:265..:267
    // matrix33.h:125 -- DWARF's call list in BrnSkyDomeManager::CreateGeometry: three Vector3Template::Set.
    void SetIdentity()
    {
        const Type lfZero = static_cast<Type>(0);
        const Type lfOne  = static_cast<Type>(1);
        xAxis.Set(lfOne,  lfZero, lfZero);
        yAxis.Set(lfZero, lfOne,  lfZero);
        zAxis.Set(lfZero, lfZero, lfOne);
    }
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
    // PS3 matrix33_operation.h:75 loops over the rows and stores each element as it is computed (matrix33.h:255).
    Matrix33Template<Type> lResult;
    for (int liRow = 0; liRow < 3; ++liRow)
    {
        lResult.SetElem(liRow, 0, lLhs.GetRow(liRow).GetX() * lRhs.GetX().GetX() + lLhs.GetRow(liRow).GetY() * lRhs.GetY().GetX() + lLhs.GetRow(liRow).GetZ() * lRhs.GetZ().GetX());
        lResult.SetElem(liRow, 1, lLhs.GetRow(liRow).GetX() * lRhs.GetX().GetY() + lLhs.GetRow(liRow).GetY() * lRhs.GetY().GetY() + lLhs.GetRow(liRow).GetZ() * lRhs.GetZ().GetY());
        lResult.SetElem(liRow, 2, lLhs.GetRow(liRow).GetX() * lRhs.GetX().GetZ() + lLhs.GetRow(liRow).GetY() * lRhs.GetY().GetZ() + lLhs.GetRow(liRow).GetZ() * lRhs.GetZ().GetZ());
    }
    return lResult;}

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
// A class: ARTIST's own symbols return `?AV?$Matrix44Template@N@012@` (0x82405780, 0x824058A0).
template <typename Type>
class Matrix44Template
{
public:
    // DWARF matrix44.h:41.
    void Set(Type lXX, Type lXY, Type lXZ, Type lXW, Type lYX, Type lYY, Type lYZ, Type lYW,
             Type lZX, Type lZY, Type lZZ, Type lZW, Type lWX, Type lWY, Type lWZ, Type lWW)
    {
        xAxis.Set(lXX, lXY, lXZ, lXW);
        yAxis.Set(lYX, lYY, lYZ, lYW);
        zAxis.Set(lZX, lZY, lZZ, lZW);
        wAxis.Set(lWX, lWY, lWZ, lWW);
    }
    Matrix44Template() {}
    // DWARF matrix44.h:84, the copy constructor: lane by lane, one statement each (PS3 lines :87..:102). ARTIST's Camera::Camera
    // 0x823C524C..0x823C52C8 addresses all sixteen doubles from the camera itself. :143 is operator=, row by row.
    Matrix44Template(const Matrix44Template& lrOther)
    {
        xAxis.SetX(lrOther.xAxis.X());
        xAxis.SetY(lrOther.xAxis.Y());
        xAxis.SetZ(lrOther.xAxis.Z());
        xAxis.SetW(lrOther.xAxis.W());
        yAxis.SetX(lrOther.yAxis.X());
        yAxis.SetY(lrOther.yAxis.Y());
        yAxis.SetZ(lrOther.yAxis.Z());
        yAxis.SetW(lrOther.yAxis.W());
        zAxis.SetX(lrOther.zAxis.X());
        zAxis.SetY(lrOther.zAxis.Y());
        zAxis.SetZ(lrOther.zAxis.Z());
        zAxis.SetW(lrOther.zAxis.W());
        wAxis.SetX(lrOther.wAxis.X());
        wAxis.SetY(lrOther.wAxis.Y());
        wAxis.SetZ(lrOther.wAxis.Z());
        wAxis.SetW(lrOther.wAxis.W());
    }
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

    // DWARF fpu/matrix44.h: the sixteen-scalar constructor, row by row.
    // DWARF matrix44.h:130, through Set (:41): PS3 Inverse<double> attributes the sixteen lanes to matrix44.h:87..:102.
    Matrix44Template(Type lXX, Type lXY, Type lXZ, Type lXW, Type lYX, Type lYY, Type lYZ, Type lYW,
                     Type lZX, Type lZY, Type lZZ, Type lZW, Type lWX, Type lWY, Type lWZ, Type lWW)
    {
        Set(lXX, lXY, lXZ, lXW, lYX, lYY, lYZ, lYW, lZX, lZY, lZZ, lZW, lWX, lWY, lWZ, lWW);
    }
    // DWARF matrix44.h:111 -- the widening constructor from the 128-bit-lane single-precision
    // rw::math::vpu::Matrix44. The X360 open-codes it as sixteen `lfs`/`stfd` pairs at the one
    // call site (0x824092FC.. and 0x8240948C..), which is exactly this element-by-element widen.
    explicit Matrix44Template(const rw::math::vpu::Matrix44& lrMatrix)
    {
        xAxis = Vector4Template<Type>(lrMatrix.xAxis);
        yAxis = Vector4Template<Type>(lrMatrix.yAxis);
        zAxis = Vector4Template<Type>(lrMatrix.zAxis);
        wAxis = Vector4Template<Type>(lrMatrix.wAxis);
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

// DWARF fpu/vector4_operation.h:279 / :105.
template <typename Type>
inline Vector4Template<Type> Subtract(const Vector4Template<Type>& lLhs, const Vector4Template<Type>& lRhs)
{
    return Vector4Template<Type>(lLhs.X() - lRhs.X(), lLhs.Y() - lRhs.Y(), lLhs.Z() - lRhs.Z(), lLhs.W() - lRhs.W());
}
template <typename Type>
inline Vector4Template<Type> operator*(const Type& lrScalar, const Vector4Template<Type>& lrVector)
{
    return Vector4Template<Type>(lrVector.X() * lrScalar, lrVector.Y() * lrScalar, lrVector.Z() * lrScalar, lrVector.W() * lrScalar);
}

// DWARF fpu/matrix44_operation.h: Mult(Vector4Template, Matrix44Template), the row vector times the matrix. ARTIST 0x823FF708.
template <typename Type>
inline Vector4Template<Type> Mult(const Vector4Template<Type>& lrVector, const Matrix44Template<Type>& lrMatrix)
{
    return Vector4Template<Type>(
        lrVector.X() * lrMatrix.xAxis.X() + lrVector.Y() * lrMatrix.yAxis.X() + lrVector.Z() * lrMatrix.zAxis.X() + lrVector.W() * lrMatrix.wAxis.X(),
        lrVector.X() * lrMatrix.xAxis.Y() + lrVector.Y() * lrMatrix.yAxis.Y() + lrVector.Z() * lrMatrix.zAxis.Y() + lrVector.W() * lrMatrix.wAxis.Y(),
        lrVector.X() * lrMatrix.xAxis.Z() + lrVector.Y() * lrMatrix.yAxis.Z() + lrVector.Z() * lrMatrix.zAxis.Z() + lrVector.W() * lrMatrix.wAxis.Z(),
        lrVector.X() * lrMatrix.xAxis.W() + lrVector.Y() * lrMatrix.yAxis.W() + lrVector.Z() * lrMatrix.zAxis.W() + lrVector.W() * lrMatrix.wAxis.W());
}

// Mult(a, b) == a * b, row-vector convention: each row of a through Mult(vector, matrix).
template <typename Type>
inline Matrix44Template<Type> Mult(const Matrix44Template<Type>& lLhs,
                                   const Matrix44Template<Type>& lRhs)
{
    return Matrix44Template<Type>(Mult(lLhs.xAxis, lRhs), Mult(lLhs.yAxis, lRhs), Mult(lLhs.zAxis, lRhs), Mult(lLhs.wAxis, lRhs));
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
    // DWARF matrix44_operation.h:238, local rm. ARTIST 0x824058A0 computes the sixteen products before the first store: the four
    // rows are temporaries, each lane times the scalar.
    Matrix44Template<Type> rm(Vector4Template<Type>(lrMatrix.xAxis.X() * lfScalar, lrMatrix.xAxis.Y() * lfScalar, lrMatrix.xAxis.Z() * lfScalar, lrMatrix.xAxis.W() * lfScalar), Vector4Template<Type>(lrMatrix.yAxis.X() * lfScalar, lrMatrix.yAxis.Y() * lfScalar, lrMatrix.yAxis.Z() * lfScalar, lrMatrix.yAxis.W() * lfScalar), Vector4Template<Type>(lrMatrix.zAxis.X() * lfScalar, lrMatrix.zAxis.Y() * lfScalar, lrMatrix.zAxis.Z() * lfScalar, lrMatrix.zAxis.W() * lfScalar), Vector4Template<Type>(lrMatrix.wAxis.X() * lfScalar, lrMatrix.wAxis.Y() * lfScalar, lrMatrix.wAxis.Z() * lfScalar, lrMatrix.wAxis.W() * lfScalar));
    return rm;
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
    // ARTIST 0x82405780 computes the sixteen differences before the first store: the four rows are temporaries.
    return Matrix44Template<Type>(Subtract(lLhs.xAxis, lRhs.xAxis), Subtract(lLhs.yAxis, lRhs.yAxis),
                                  Subtract(lLhs.zAxis, lRhs.zAxis), Subtract(lLhs.wAxis, lRhs.wAxis));
}
template <typename Type>
inline Matrix44Template<Type> operator-(const Matrix44Template<Type>& lLhs,
                                        const Matrix44Template<Type>& lRhs)
{
    return Subtract(lLhs, lRhs);
}

// DWARF fpu/matrix44_operation.h:201, the cofactor expansion along the first row. ARTIST 0x823FAAE8.
template <typename Type>
inline Type Determinant(const Matrix44Template<Type>& lrMatrix)
{
    return ((lrMatrix.wAxis.Y() * lrMatrix.zAxis.W() - lrMatrix.zAxis.Y() * lrMatrix.wAxis.W()) * lrMatrix.yAxis.Z() + (lrMatrix.zAxis.Y() * lrMatrix.wAxis.Z() - lrMatrix.wAxis.Y() * lrMatrix.zAxis.Z()) * lrMatrix.yAxis.W() + (lrMatrix.zAxis.Z() * lrMatrix.wAxis.W() - lrMatrix.zAxis.W() * lrMatrix.wAxis.Z()) * lrMatrix.yAxis.Y()) * lrMatrix.xAxis.X()
         + ((lrMatrix.zAxis.X() * lrMatrix.wAxis.W() - lrMatrix.wAxis.X() * lrMatrix.zAxis.W()) * lrMatrix.yAxis.Z() + (lrMatrix.wAxis.X() * lrMatrix.zAxis.Z() - lrMatrix.zAxis.X() * lrMatrix.wAxis.Z()) * lrMatrix.yAxis.W() + (lrMatrix.zAxis.W() * lrMatrix.wAxis.Z() - lrMatrix.zAxis.Z() * lrMatrix.wAxis.W()) * lrMatrix.yAxis.X()) * lrMatrix.xAxis.Y()
         + ((lrMatrix.wAxis.X() * lrMatrix.zAxis.W() - lrMatrix.zAxis.X() * lrMatrix.wAxis.W()) * lrMatrix.yAxis.Y() + (lrMatrix.wAxis.Y() * lrMatrix.zAxis.X() - lrMatrix.zAxis.Y() * lrMatrix.wAxis.X()) * lrMatrix.yAxis.W() + (lrMatrix.zAxis.Y() * lrMatrix.wAxis.W() - lrMatrix.wAxis.Y() * lrMatrix.zAxis.W()) * lrMatrix.yAxis.X()) * lrMatrix.xAxis.Z()
         + ((lrMatrix.zAxis.Y() * lrMatrix.wAxis.X() - lrMatrix.wAxis.Y() * lrMatrix.zAxis.X()) * lrMatrix.yAxis.Z() + (lrMatrix.wAxis.Y() * lrMatrix.zAxis.Z() - lrMatrix.zAxis.Y() * lrMatrix.wAxis.Z()) * lrMatrix.yAxis.X() + (lrMatrix.zAxis.X() * lrMatrix.wAxis.Z() - lrMatrix.wAxis.X() * lrMatrix.zAxis.Z()) * lrMatrix.yAxis.Y()) * lrMatrix.xAxis.W();
}

// DWARF fpu/matrix44_operation.h:323, the general 4x4 inverse. ARTIST 0x82405210 calls Determinant, publishes it, and returns
// the zero matrix for a singular input (0x82405244..0x8240529C).
template <typename Type>
inline Matrix44Template<Type> Inverse(const Matrix44Template<Type>& lrMatrix, Type& lrDeterminant)
{
    lrDeterminant = Determinant(lrMatrix);
    if (lrDeterminant == static_cast<Type>(0))
    {
        const Type lfZero = static_cast<Type>(0);
        return Matrix44Template<Type>(lfZero, lfZero, lfZero, lfZero, lfZero, lfZero, lfZero, lfZero,
                                      lfZero, lfZero, lfZero, lfZero, lfZero, lfZero, lfZero, lfZero);
    }

    const Type lfInverseDeterminant = static_cast<Type>(1) / lrDeterminant;
    return Matrix44Template<Type>(
        ((lrMatrix.zAxis.Z() * lrMatrix.wAxis.W() - lrMatrix.zAxis.W() * lrMatrix.wAxis.Z()) * lrMatrix.yAxis.Y() + (lrMatrix.zAxis.W() * lrMatrix.wAxis.Y() - lrMatrix.zAxis.Y() * lrMatrix.wAxis.W()) * lrMatrix.yAxis.Z() + (lrMatrix.zAxis.Y() * lrMatrix.wAxis.Z() - lrMatrix.zAxis.Z() * lrMatrix.wAxis.Y()) * lrMatrix.yAxis.W()) * lfInverseDeterminant,
        ((lrMatrix.zAxis.W() * lrMatrix.wAxis.Z() - lrMatrix.zAxis.Z() * lrMatrix.wAxis.W()) * lrMatrix.xAxis.Y() + (lrMatrix.zAxis.Y() * lrMatrix.wAxis.W() - lrMatrix.zAxis.W() * lrMatrix.wAxis.Y()) * lrMatrix.xAxis.Z() + (lrMatrix.zAxis.Z() * lrMatrix.wAxis.Y() - lrMatrix.zAxis.Y() * lrMatrix.wAxis.Z()) * lrMatrix.xAxis.W()) * lfInverseDeterminant,
        ((lrMatrix.yAxis.Z() * lrMatrix.wAxis.W() - lrMatrix.yAxis.W() * lrMatrix.wAxis.Z()) * lrMatrix.xAxis.Y() + (lrMatrix.yAxis.W() * lrMatrix.wAxis.Y() - lrMatrix.yAxis.Y() * lrMatrix.wAxis.W()) * lrMatrix.xAxis.Z() + (lrMatrix.yAxis.Y() * lrMatrix.wAxis.Z() - lrMatrix.yAxis.Z() * lrMatrix.wAxis.Y()) * lrMatrix.xAxis.W()) * lfInverseDeterminant,
        ((lrMatrix.yAxis.W() * lrMatrix.zAxis.Z() - lrMatrix.yAxis.Z() * lrMatrix.zAxis.W()) * lrMatrix.xAxis.Y() + (lrMatrix.yAxis.Y() * lrMatrix.zAxis.W() - lrMatrix.yAxis.W() * lrMatrix.zAxis.Y()) * lrMatrix.xAxis.Z() + (lrMatrix.yAxis.Z() * lrMatrix.zAxis.Y() - lrMatrix.yAxis.Y() * lrMatrix.zAxis.Z()) * lrMatrix.xAxis.W()) * lfInverseDeterminant,
        ((lrMatrix.zAxis.W() * lrMatrix.wAxis.Z() - lrMatrix.zAxis.Z() * lrMatrix.wAxis.W()) * lrMatrix.yAxis.X() + (lrMatrix.zAxis.X() * lrMatrix.wAxis.W() - lrMatrix.zAxis.W() * lrMatrix.wAxis.X()) * lrMatrix.yAxis.Z() + (lrMatrix.zAxis.Z() * lrMatrix.wAxis.X() - lrMatrix.zAxis.X() * lrMatrix.wAxis.Z()) * lrMatrix.yAxis.W()) * lfInverseDeterminant,
        ((lrMatrix.zAxis.Z() * lrMatrix.wAxis.W() - lrMatrix.zAxis.W() * lrMatrix.wAxis.Z()) * lrMatrix.xAxis.X() + (lrMatrix.zAxis.W() * lrMatrix.wAxis.X() - lrMatrix.zAxis.X() * lrMatrix.wAxis.W()) * lrMatrix.xAxis.Z() + (lrMatrix.zAxis.X() * lrMatrix.wAxis.Z() - lrMatrix.zAxis.Z() * lrMatrix.wAxis.X()) * lrMatrix.xAxis.W()) * lfInverseDeterminant,
        ((lrMatrix.yAxis.W() * lrMatrix.wAxis.Z() - lrMatrix.yAxis.Z() * lrMatrix.wAxis.W()) * lrMatrix.xAxis.X() + (lrMatrix.yAxis.X() * lrMatrix.wAxis.W() - lrMatrix.yAxis.W() * lrMatrix.wAxis.X()) * lrMatrix.xAxis.Z() + (lrMatrix.yAxis.Z() * lrMatrix.wAxis.X() - lrMatrix.yAxis.X() * lrMatrix.wAxis.Z()) * lrMatrix.xAxis.W()) * lfInverseDeterminant,
        ((lrMatrix.yAxis.Z() * lrMatrix.zAxis.W() - lrMatrix.yAxis.W() * lrMatrix.zAxis.Z()) * lrMatrix.xAxis.X() + (lrMatrix.yAxis.W() * lrMatrix.zAxis.X() - lrMatrix.yAxis.X() * lrMatrix.zAxis.W()) * lrMatrix.xAxis.Z() + (lrMatrix.yAxis.X() * lrMatrix.zAxis.Z() - lrMatrix.yAxis.Z() * lrMatrix.zAxis.X()) * lrMatrix.xAxis.W()) * lfInverseDeterminant,
        ((lrMatrix.zAxis.Y() * lrMatrix.wAxis.W() - lrMatrix.zAxis.W() * lrMatrix.wAxis.Y()) * lrMatrix.yAxis.X() + (lrMatrix.zAxis.W() * lrMatrix.wAxis.X() - lrMatrix.zAxis.X() * lrMatrix.wAxis.W()) * lrMatrix.yAxis.Y() + (lrMatrix.zAxis.X() * lrMatrix.wAxis.Y() - lrMatrix.zAxis.Y() * lrMatrix.wAxis.X()) * lrMatrix.yAxis.W()) * lfInverseDeterminant,
        ((lrMatrix.zAxis.W() * lrMatrix.wAxis.Y() - lrMatrix.zAxis.Y() * lrMatrix.wAxis.W()) * lrMatrix.xAxis.X() + (lrMatrix.zAxis.X() * lrMatrix.wAxis.W() - lrMatrix.zAxis.W() * lrMatrix.wAxis.X()) * lrMatrix.xAxis.Y() + (lrMatrix.zAxis.Y() * lrMatrix.wAxis.X() - lrMatrix.zAxis.X() * lrMatrix.wAxis.Y()) * lrMatrix.xAxis.W()) * lfInverseDeterminant,
        ((lrMatrix.yAxis.Y() * lrMatrix.wAxis.W() - lrMatrix.yAxis.W() * lrMatrix.wAxis.Y()) * lrMatrix.xAxis.X() + (lrMatrix.yAxis.W() * lrMatrix.wAxis.X() - lrMatrix.yAxis.X() * lrMatrix.wAxis.W()) * lrMatrix.xAxis.Y() + (lrMatrix.yAxis.X() * lrMatrix.wAxis.Y() - lrMatrix.yAxis.Y() * lrMatrix.wAxis.X()) * lrMatrix.xAxis.W()) * lfInverseDeterminant,
        ((lrMatrix.yAxis.W() * lrMatrix.zAxis.Y() - lrMatrix.yAxis.Y() * lrMatrix.zAxis.W()) * lrMatrix.xAxis.X() + (lrMatrix.yAxis.X() * lrMatrix.zAxis.W() - lrMatrix.yAxis.W() * lrMatrix.zAxis.X()) * lrMatrix.xAxis.Y() + (lrMatrix.yAxis.Y() * lrMatrix.zAxis.X() - lrMatrix.yAxis.X() * lrMatrix.zAxis.Y()) * lrMatrix.xAxis.W()) * lfInverseDeterminant,
        ((lrMatrix.zAxis.Z() * lrMatrix.wAxis.Y() - lrMatrix.zAxis.Y() * lrMatrix.wAxis.Z()) * lrMatrix.yAxis.X() + (lrMatrix.zAxis.X() * lrMatrix.wAxis.Z() - lrMatrix.zAxis.Z() * lrMatrix.wAxis.X()) * lrMatrix.yAxis.Y() + (lrMatrix.zAxis.Y() * lrMatrix.wAxis.X() - lrMatrix.zAxis.X() * lrMatrix.wAxis.Y()) * lrMatrix.yAxis.Z()) * lfInverseDeterminant,
        ((lrMatrix.zAxis.Y() * lrMatrix.wAxis.Z() - lrMatrix.zAxis.Z() * lrMatrix.wAxis.Y()) * lrMatrix.xAxis.X() + (lrMatrix.zAxis.Z() * lrMatrix.wAxis.X() - lrMatrix.zAxis.X() * lrMatrix.wAxis.Z()) * lrMatrix.xAxis.Y() + (lrMatrix.zAxis.X() * lrMatrix.wAxis.Y() - lrMatrix.zAxis.Y() * lrMatrix.wAxis.X()) * lrMatrix.xAxis.Z()) * lfInverseDeterminant,
        ((lrMatrix.yAxis.Z() * lrMatrix.wAxis.Y() - lrMatrix.yAxis.Y() * lrMatrix.wAxis.Z()) * lrMatrix.xAxis.X() + (lrMatrix.yAxis.X() * lrMatrix.wAxis.Z() - lrMatrix.yAxis.Z() * lrMatrix.wAxis.X()) * lrMatrix.xAxis.Y() + (lrMatrix.yAxis.Y() * lrMatrix.wAxis.X() - lrMatrix.yAxis.X() * lrMatrix.wAxis.Y()) * lrMatrix.xAxis.Z()) * lfInverseDeterminant,
        ((lrMatrix.yAxis.Y() * lrMatrix.zAxis.Z() - lrMatrix.yAxis.Z() * lrMatrix.zAxis.Y()) * lrMatrix.xAxis.X() + (lrMatrix.yAxis.Z() * lrMatrix.zAxis.X() - lrMatrix.yAxis.X() * lrMatrix.zAxis.Z()) * lrMatrix.xAxis.Y() + (lrMatrix.yAxis.X() * lrMatrix.zAxis.Y() - lrMatrix.yAxis.Y() * lrMatrix.zAxis.X()) * lrMatrix.xAxis.Z()) * lfInverseDeterminant);
}

// DWARF fpu/matrix44_operation.h:316, the determinant-discarding overload. BrnPostFxShader::Render expands it: ARTIST
// 0x82409410 passes an unset stack double for the determinant.
template <typename Type>
inline Matrix44Template<Type> Inverse(const Matrix44Template<Type>& lrMatrix)
{
    Type lfDeterminant;
    return Inverse(lrMatrix, lfDeterminant);
}

} } }

namespace rw { namespace math { namespace fpu {
// ARTIST 0x8231A570 and rwmath 1.02.00 fpu/vector3_operation.h:169.
template<typename Type>
inline bool IsSimilar(const Vector3Template<Type>& a, const Vector3Template<Type>& b, Type tolerance)
{
    return Abs(a.X() - b.X()) <= tolerance
        && Abs(a.Y() - b.Y()) <= tolerance
        && Abs(a.Z() - b.Z()) <= tolerance;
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

namespace rw
{
// DecFIGS fpu/vector2.h:143. Empty like the scalar swaps of rw/core/base/endianswap.h: the serialised data has the console's own
// byte order (BrnFlapt::TextField::FixUp and FixDown, inlined at 0x82470D70 and 0x82470B08, hold no code for it).
template <typename T>
inline void EndianSwap(math::fpu::Vector2Template<T>&) {}
}
