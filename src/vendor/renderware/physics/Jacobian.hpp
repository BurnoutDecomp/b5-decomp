#pragma once

#include "types.hpp"
#include "rw/physics/quaternion.h"
#include "rw/physics/xenonconstants.h"
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"   // fpu::Vector3Template
#include "rw/math/vpu/types.h"   // rw::math::vpu::{Quaternion, Vector3, Vector4, Matrix33}
#include "rw/math/vpu/vector4_operation.h"   // MultAdd

// ===========================================================================
// rw::physics::Jacobian_RQD -- the "rotational quaternion-derivative" Jacobian
// block of a RenderWare physics constraint. JointJacobian::Build and
// DriveJacobian::Build call Create() to fill a 4x4 (16-float) Jacobian from two
// quaternion-shaped 4-vectors.
//
// OWNING HOME for the two functions the X360 binary defines in this bucket:
//     rw::physics::Jacobian_RQD::Create      @ 0x82BC0FA8
//     rw::physics::DriveJacobian::GetMatIBT  @ 0x82BC1128
// and the declaration home for the two constraint builders:
//     rw::physics::JointJacobian::Build      @ 0x82BC42E8   (JointJacobian_Build.cpp)
//     rw::physics::DriveJacobian::Build      @ 0x82BC5590   (DriveJacobian_Build.cpp)
//
// No DWARF hints exist for the jacobian RECORD: the SDK defines it as a private type inside
// the .cpp, so it ships no jacobian.h. Every offset below is X360's, read off X360 stores.
// ===========================================================================

namespace rw
{
namespace physics
{

// u * M: three fused products over the zero register (0x82BC4CA4..0x82BC4D5C, 0x82BC17A4..0x82BC1860). The name is ours. The lanes
// are read through the vector class: with bare vspltw JointJacobian::Build comes out 60 bytes short and its joint, frames and limits
// in other registers than ARTIST's r27, r26 and r28. Still open there: three dead stores of the angular axes that ARTIST lacks.
__forceinline rw::math::vpu::Vector4 TransformRows(const rw::math::vpu::Vector4& u, const rw::math::vpu::Vector4& row0, const rw::math::vpu::Vector4& row1,
                                                   const rw::math::vpu::Vector4& row2, const rw::math::vpu::Vector4& zero)
{
    using rw::math::vpu::Vector4;
    return MultAdd(row2, Vector4(u.Z()), MultAdd(row1, Vector4(u.Y()), MultAdd(row0, Vector4(u.X()), zero)));
}

// A body's float triple read as a whole register, its fourth word included.
inline rw::math::vpu::Vector3 LoadVector3(const rw::math::fpu::Vector3Template<f32>& v)
{
    return rw::math::vpu::Vector3(__lvx(&v, 0));
}

// ARTIST 0x82BC5788..0x82BC5828, 0x82BC458C..0x82BC4660: linear + Cross(angular, r), fused, with the library's own swizzles. The
// angular triple is read once per swizzle (0x82BC5778..0x82BC5798 keeps two copies of it). Both builders share it; the name is ours.
__forceinline rw::math::vpu::Vector3 PointMotion(const rw::math::fpu::Vector3Template<f32>& linear, const rw::math::fpu::Vector3Template<f32>& angular,
                                                 rw::math::vpu::Vector3::InParam r)
{
    const __vector4 yzx = __lvx(Swizzle_YZXW, 0);
    const __vector4 zxy = __lvx(Swizzle_ZXYW, 0);
    return rw::math::vpu::Vector3(__vmaddfp(__vperm(r.mV, r.mV, zxy), __vperm(__lvx(&angular, 0), __lvx(&angular, 0), yzx),
                                            __vnmsubfp(__vperm(r.mV, r.mV, yzx), __vperm(__lvx(&angular, 0), __lvx(&angular, 0), zxy),
                                                       __lvx(&linear, 0))));
}

class Jacobian_RQD
{
public:
    // @ 0x82BC0FA8 -- build the 16-float (4x4) Jacobian into mData from the two input
    // quaternions. Returns this. X360: r3 = this, r4 = lpA, r5 = lpB.
    //
    // SOLVED IN CLOSED FORM: the 64 bytes it writes are the 4x4 ROW-MAJOR matrix of the
    // quaternion map  x |-> conj(A) (x) x (x) B  in the basis (i, j, k, 1) with components
    // ordered (x, y, z, w), i.e. M = L(conj A).R(B). Column 3 is therefore conj(A) (x) B
    // itself, the relative orientation -- which is what makes this the jacobian of a
    // relative-orientation constraint, and is exactly how JointJacobian::Build uses it
    // (it gathers the four .w components into one 16-byte local and feeds THAT to
    // UnitQuaternionToMatrix, which only accepts a unit quaternion).
    //
    // The two inputs are quaternions -- the callers pass qA' and qB', each a Hamilton
    // product of a body orientation with a frame orientation. (This declaration used to
    // spell them as a local `Vec4 {lane0..lane3}` struct; it is the vpu Quaternion, and
    // naming it as such is what lets the two Build bodies call this without a cast.)
    Jacobian_RQD* Create(const Quaternion* lpA, const Quaternion* lpB);

    // Both builders clear the sixteen floats before they compose the quaternions (0x82BC55DC..0x82BC5670, 0x82BC4330..0x82BC43CC).
    Jacobian_RQD()
    {
        mData[0]  = 0.0f; mData[1]  = 0.0f; mData[2]  = 0.0f; mData[3]  = 0.0f;
        mData[4]  = 0.0f; mData[5]  = 0.0f; mData[6]  = 0.0f; mData[7]  = 0.0f;
        mData[8]  = 0.0f; mData[9]  = 0.0f; mData[10] = 0.0f; mData[11] = 0.0f;
        mData[12] = 0.0f; mData[13] = 0.0f; mData[14] = 0.0f; mData[15] = 0.0f;
    }

    // Row i of the 4x4, as the (x,y,z,w) quadruple at mData[4*i .. 4*i+3].
    f32 RowX(u32 luRow) const { return mData[luRow * 4u + 0u]; }
    f32 RowY(u32 luRow) const { return mData[luRow * 4u + 1u]; }
    f32 RowZ(u32 luRow) const { return mData[luRow * 4u + 2u]; }
    f32 RowW(u32 luRow) const { return mData[luRow * 4u + 3u]; }

    CGS_ALIGN(16) f32 mData[16];   // +0x00..+0x3C  the 4x4 Jacobian block
};

// ARTIST writes 24 consecutive 16-byte rows at stride 0x180. The W words
// of rows 0, 1, 4 and 12 carry reaction-block addresses, spy flag and node.
struct Jacobian
{
    rw::math::vpu::Vector4 mRows[24];
};
CGS_STATIC_ASSERT((sizeof(Jacobian) == 0x180), "ARTIST Jacobian stride");
inline u32 JacobianStride() { return static_cast<u32>(sizeof(Jacobian)); }
const u32 KU_JACOBIAN_STRIDE_X360 = 0x180u;

class Joint;
class Drive;
class Simulation;

struct JointJacobian : public Jacobian
{
    // @ 0x82BC42E8 (873 X360 instructions).
    // SIGNATURE: three registers at the call site -- JointBatchBuild @0x82BC6A30 passes
    // r3 = m_JJ_Stack + m_JT_Count*0x180, r4 = the Joint, r5 = the Simulation, and Build
    // dereferences r5 only at +0xA0 = m_TimeStep. (The DecFIGS mangled name carries a
    // 4-argument PS3/SPU form `Build(const Joint&, int, const JointRefs&, Simulation*)`;
    // those two extra parameters do not exist in this build.)
    void Build(const Joint& lrJoint, Simulation* lpSim);
};

struct DriveJacobian : public Jacobian
{
    // @ 0x82BC5590 (1320 X360 instructions) -- same 3-parameter shape.
    void Build(const Drive& lrDrive, Simulation* lpSim);

    // @ 0x82BC1128 -- gather the nine MatIBT scalar lanes of a jacobian record into a 3x3
    // matrix held as three 16-byte rows. Debug/spy only: its two callers are
    // SpyJointJacobians @0x82BC24F8 and SpyDriveJacobians @0x82BC3010, which is also the
    // proof that JOINT and DRIVE jacobians share this sub-layout.
    //     MatIBT[i][j] == *(jac + 0xDC + i*0x40 + j*0x10)
    static rw::math::vpu::Matrix33* GetMatIBT(rw::math::vpu::Matrix33* lpDst,
                                              const Jacobian* lpJac);
};

// ARTIST 0x82BC0FA8: sixteen sums of four products, in the order of its stores. An inline that is not expanded, like
// UnitQuaternionToMatrix.
inline Jacobian_RQD* Jacobian_RQD::Create(const Quaternion* lpA, const Quaternion* lpB)
{
    // This order of the copies gives ARTIST's sixteen sums term by term: the compiler sorts the terms by it.
    const f32 b0 = lpB->x;
    const f32 b1 = lpB->y;
    const f32 b3 = lpB->w;
    const f32 b2 = lpB->z;
    const f32 a0 = lpA->x;
    const f32 a3 = lpA->w;
    const f32 a2 = lpA->z;
    const f32 a1 = lpA->y;
    mData[2] = b0 * a2 + b2 * a0 - b1 * a3 - b3 * a1;
    mData[3] = b0 * a3 - b3 * a0 + b1 * a2 - b2 * a1;
    mData[0] = b0 * a0 + b3 * a3 - b1 * a1 - b2 * a2;
    mData[4] = b1 * a0 + b0 * a1 - b2 * a3 - b3 * a2;
    mData[5] = b1 * a1 + b3 * a3 - b2 * a2 - b0 * a0;
    mData[7] = b1 * a3 - b3 * a1 + b2 * a0 - b0 * a2;
    mData[8] = b3 * a1 + b1 * a3 + b0 * a2 + b2 * a0;
    mData[10] = b2 * a2 + b3 * a3 - b0 * a0 - b1 * a1;
    mData[11] = b2 * a3 - b3 * a2 + b0 * a1 - b1 * a0;
    mData[12] = b3 * a0 - b0 * a3 + b1 * a2 - b2 * a1;
    mData[13] = b3 * a1 - b1 * a3 + b2 * a0 - b0 * a2;
    mData[1] = b3 * a2 + b2 * a3 + b1 * a0 + b0 * a1;
    mData[6] = b2 * a1 + b1 * a2 + b3 * a0 + b0 * a3;
    mData[9] = b2 * a1 + b1 * a2 - b0 * a3 - b3 * a0;
    mData[14] = b3 * a2 - b2 * a3 + b0 * a1 - b1 * a0;
    mData[15] = b2 * a2 + b1 * a1 + b0 * a0 + b3 * a3;

    return this;
}

// ARTIST 0x82BC1128: the last lanes of the three groups, row by row (0xDC / 0xEC / 0xFC, 0x11C.., 0x15C..). An inline that is not
// expanded: SpyJointJacobians saves its registers over the call (0x82BC25C4) although one unit holds both.
inline rw::math::vpu::Matrix33* DriveJacobian::GetMatIBT(rw::math::vpu::Matrix33* lpDst,
                                                  const Jacobian* lpJac)
{
    // The three rows are constructor arguments, so the last is built first (0x82BC1128 reads +0x15C first).
    *lpDst = rw::math::vpu::Matrix33(
        rw::math::vpu::Vector3(lpJac->mRows[13].mV.v[3], lpJac->mRows[14].mV.v[3], lpJac->mRows[15].mV.v[3]),
        rw::math::vpu::Vector3(lpJac->mRows[17].mV.v[3], lpJac->mRows[18].mV.v[3], lpJac->mRows[19].mV.v[3]),
        rw::math::vpu::Vector3(lpJac->mRows[21].mV.v[3], lpJac->mRows[22].mV.v[3], lpJac->mRows[23].mV.v[3]));
    return lpDst;
}

} // namespace physics
} // namespace rw
