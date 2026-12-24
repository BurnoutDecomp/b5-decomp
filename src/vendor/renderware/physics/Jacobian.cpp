#include "vendor/renderware/physics/Jacobian.hpp"

// ===========================================================================
// rw::physics jacobian bucket -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
//   Jacobian_RQD::Create      @ 0x82BC0FA8
//   DriveJacobian::GetMatIBT  @ 0x82BC1128
//
// Both are pure scalar (Create is fmuls/fadds/fsubs, GetMatIBT is lfs/stfs plus three
// 16-byte stores), so both transcribe store-for-store as portable float maths.
// ===========================================================================

namespace rw
{
namespace physics
{

// ---------------------------------------------------------------------------
// Jacobian_RQD::Create @ 0x82BC0FA8
//
// Each of the 16 output stores is one sum of four products, in the asm's store order and operand order. Inputs:
//   lpA (r4): a0..a3 = lfs 0/4/8/0xC(r4)      -- qA'
//   lpB (r5): b0..b3 = lfs 0/4/8/0xC(r5)      -- qB'
// Output mData[i] is the store at byte offset 4*i.
//
// ⚠️ +0x2C and +0x38 are NEAR-MIRRORS: the same four products with the opposite sign on the
// (b*a) pair. X360 emits two separate subtractions in opposite order (0x82BC1024
// `fsubs f22,f29,f1` vs 0x82BC10B4 `fsubs f29,f1,f29`). Do not copy one line to the other.
//
// ⚠️ BurnoutPR's `return a3` is a Hex-Rays artefact (a3 was live in eax). X360 never
// reassigns r3, so the function returns the destination.
// ---------------------------------------------------------------------------
Jacobian_RQD* Jacobian_RQD::Create(const rw::math::vpu::Quaternion* lpA,
                                   const rw::math::vpu::Quaternion* lpB)
{
    const f32 a0 = lpA->mV.v[0], a1 = lpA->mV.v[1], a2 = lpA->mV.v[2], a3 = lpA->mV.v[3];
    const f32 b0 = lpB->mV.v[0], b1 = lpB->mV.v[1], b2 = lpB->mV.v[2], b3 = lpB->mV.v[3];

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

// ---------------------------------------------------------------------------
// DriveJacobian::GetMatIBT @ 0x82BC1128   (38 instructions, all read this wave)
//
// Gathers the nine MatIBT scalar lanes into a 3x3 matrix held as three 16-byte rows:
//     MatIBT[i][j] = *(jac + 0xDC + i*0x40 + j*0x10)
// i.e. row i reads +0xDC/+0xEC/+0xFC, then +0x11C/+0x12C/+0x13C, then +0x15C/+0x16C/+0x17C
// -- which are the `.w` lanes of record rows {13,14,15}, {17,18,19}, {21,22,23}.
//
// The destination's w lane is explicitly zeroed (`li r11,0` plus three `stw`) BEFORE the
// three `stvx128`, so the rows go out as (x, y, z, 0).
// ---------------------------------------------------------------------------
rw::math::vpu::Matrix33* DriveJacobian::GetMatIBT(rw::math::vpu::Matrix33* lpDst,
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
