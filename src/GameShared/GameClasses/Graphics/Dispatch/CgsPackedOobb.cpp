#include "GameShared/GameClasses/Graphics/Dispatch/CgsPackedOobb.h"
#include "SDKs/EATech/include/rw/math/vpu/matrix44.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"   // GetVector4_Zero
#include "SDKs/EATech/include/rw/math/vpl/vec_operation.h"
#include "rw/math/vpu/matrix44_operation.h"
#include "rw/math/vpu/vector4_operation.h"   // Normalize(Quaternion)

// ===========================================================================
// CgsGraphics::PackedOobb::ToMatrix @ 0x827EE300 and MultiplyByMatrix @ 0x827F0438.
//
// The five permute controls are PackedOobb's dynamically initialised constants (DWARF CgsPackedOobb.h:80..84): .bss on the console,
// written by the CRT initialisers 0x82C6C568 (K_POS_EXP_PERMUTE -> 0x830113C0), 0x82C6C5A8 (K_SCALE_EXP_PERMUTE -> 0x83011220),
// 0x82C6C5E8 (K_QUAT_PERMUTE -> 0x83011130), 0x82C6C640 (K_POSITION_PERMUTE -> 0x830113A0) and 0x82C6C698 (K_SCALE_PERMUTE -> 0x83011370).
// Their words (read from those initialisers, console byte order) pin the packed 16 bytes:
//   [0..1]  position scale  -- the top 16 bits of an IEEE float
//   [2..7]  position x/y/z  -- s16 fixed, vcfsx 0x1F
//   [8]     scale exponent  -- lands at bit 23 after `vsrw 1` => 2^(b - 127)
//   [9..11] scale mantissa x/y/z -- u8, vcfux 0x18
//   [12..15] quaternion x/y/z/w  -- u8, vcfsx 0x1F
// Indices 0x10+ select the zero operand of the vperm.
// ===========================================================================

namespace CgsGraphics
{

// DWARF CgsPackedOobb.cpp:221, inlined in the five initialisers below (stw x4, lvrx, lvlx, vor).
rw::math::vpu::VectorIntrinsic PackedOobb::LoadIntrinsic(u32 luWord0, u32 luWord1, u32 luWord2, u32 luWord3)
{
    u32 lauVector[4] = { luWord0, luWord1, luWord2, luWord3 };
    return rw::math::vpl::VecLoadUnaligned(lauVector, 0);
}

const rw::math::vpu::VectorIntrinsic PackedOobb::K_POS_EXP_PERMUTE = LoadIntrinsic(0x00011111u, 0x00011111u, 0x00011111u, 0x00011111u);   // 0x830113C0
const rw::math::vpu::VectorIntrinsic PackedOobb::K_SCALE_EXP_PERMUTE = LoadIntrinsic(0x08111111u, 0x08111111u, 0x08111111u, 0x08111111u); // 0x83011220
const rw::math::vpu::VectorIntrinsic PackedOobb::K_QUAT_PERMUTE = LoadIntrinsic(0x0C0C0C0Cu, 0x0D0D0D0Du, 0x0E0E0E0Eu, 0x0F0F0F0Fu);     // 0x83011130
const rw::math::vpu::VectorIntrinsic PackedOobb::K_POSITION_PERMUTE = LoadIntrinsic(0x02030203u, 0x04050405u, 0x06070607u, 0x11111111u); // 0x830113A0
const rw::math::vpu::VectorIntrinsic PackedOobb::K_SCALE_PERMUTE = LoadIntrinsic(0x11090909u, 0x110A0A0Au, 0x110B0B0Bu, 0x11111111u);    // 0x83011370
void PackedOobb::ToMatrix(rw::math::vpu::Matrix44& lMatrixOut) const
{
    // Locals as DWARF CgsPackedOobb.cpp:247-263 lists them. The five K_* controls are PackedOobb's dynamically initialised constants
    // (ARTIST 0x83011130 / 0x83011220 / 0x83011370 / 0x830113A0 / 0x830113C0); the packed word is the member register, read with lvx128
    // (0x827EE308).
    rw::math::vpu::VectorIntrinsic lPosExpScale;
    rw::math::vpu::VectorIntrinsic lScaleExpBits;
    rw::math::vpu::VectorIntrinsic lScaleExpScale;
    rw::math::vpu::VectorIntrinsic lPosInt;
    rw::math::vpu::VectorIntrinsic lPosN;
    rw::math::vpu::Vector3 lPosition;
    rw::math::vpu::VectorIntrinsic lScaleInt;
    rw::math::vpu::VectorIntrinsic lScaleN;
    rw::math::vpu::Vector3 lScale;
    rw::math::vpu::Quaternion lQuaternion;
    rw::math::vpu::VectorIntrinsic lQuatInt;

    lPosExpScale = rw::math::vpl::VecPermute(mPackedBB, rw::math::vpu::GetVector4_Zero(), K_POS_EXP_PERMUTE);
    lScaleExpBits = rw::math::vpl::VecPermute(mPackedBB, rw::math::vpu::GetVector4_Zero(), K_SCALE_EXP_PERMUTE);
    lScaleExpScale = rw::math::vpl::VecShiftRightImm_UInt<1>(lScaleExpBits);
    lPosInt = rw::math::vpl::VecPermute(mPackedBB, rw::math::vpu::GetVector4_Zero(), K_POSITION_PERMUTE);
    lPosN = rw::math::vpl::VecConvertSignedFixedPointToFloat<31>(lPosInt);
    lPosition = rw::math::vpu::Vector3(__vmulfp(lPosN, lPosExpScale));
    lScaleInt = rw::math::vpl::VecPermute(mPackedBB, rw::math::vpu::GetVector4_Zero(), K_SCALE_PERMUTE);
    lScaleN = rw::math::vpl::VecConvertUnsignedFixedPointToFloat<24>(lScaleInt);
    lScale = rw::math::vpu::Vector3(__vmulfp(lScaleN, lScaleExpScale));
    lQuatInt = rw::math::vpl::VecPermute(mPackedBB, rw::math::vpu::GetVector4_Zero(), K_QUAT_PERMUTE);
    lQuaternion = rw::math::vpl::VecConvertSignedFixedPointToFloat<31>(lQuatInt);
    lMatrixOut = rw::math::vpu::Matrix44FromScaleQuaternionTranslation(lScale, rw::math::vpu::Normalize(lQuaternion), lPosition);
}

// DecFIGS CgsPackedOobb.h:107 names the decoded matrix lBoxMatrix.
// ARTIST 0x827F044C decodes it before multiplying the two full matrices.
void PackedOobb::MultiplyByMatrix(const rw::math::vpu::Matrix44& lMatrixIn,
                                  rw::math::vpu::Matrix44& lMatrixOut) const
{
    rw::math::vpu::Matrix44 lBoxMatrix;
    ToMatrix(lBoxMatrix);
    lMatrixOut = lBoxMatrix * lMatrixIn;
}

} // namespace CgsGraphics