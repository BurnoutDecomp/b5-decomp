#pragma once

// ===========================================================================
// CgsGraphics::PackedOobb -- a 16-byte packed oriented bounding box (position +
// quaternion + scale, bit-packed into one VMX register).
//
// SHAPE from the DecFIGS dwarfdump for GameShared/GameClasses/Graphics/Dispatch/CgsPackedOobb.h: one private register member `mPackedBB`
// (h:58, VectorIntrinsic), the five static permute controls K_POS_EXP_PERMUTE / K_SCALE_EXP_PERMUTE / K_QUAT_PERMUTE /
// K_POSITION_PERMUTE / K_SCALE_PERMUTE (h:80..84), and Construct / LoadIntrinsic / CalcExponent / ToMatrix / MultiplyByMatrix /
// GetPosition. Only ToMatrix and MultiplyByMatrix are bodied in this TU; the rest are declared (their addresses live in other TUs).
// ===========================================================================

#include "types.hpp"
#include <rw/math/vpu/types.h>

namespace CgsGraphics
{

class PackedOobb
{
public:
    // @ 0x827EE300 -- decode this packed OOBB into lMatrixOut (4 rows xyz/w).
    // (X360 __fastcall: r3=this, r4=&lMatrixOut.)
    void ToMatrix(rw::math::vpu::Matrix44& lMatrixOut) const;

    // Declared to match the DWARF class shape; bodied in their own TUs.
    void                Construct(const rw::math::vpu::Vector3& roPosition,
                                  const void* lpQuaternion,
                                  const rw::math::vpu::Vector3& roScale);
    void                MultiplyByMatrix(const rw::math::vpu::Matrix44& roIn,
                                         rw::math::vpu::Matrix44& roOut) const;
    rw::math::vpu::Vector3 GetPosition() const;

    // h:51 (body CgsPackedOobb.cpp:221): four words into one register; ARTIST inlines it in the K_* initialisers.
    static rw::math::vpu::VectorIntrinsic LoadIntrinsic(u32 luWord0, u32 luWord1, u32 luWord2, u32 luWord3);

private:
    // h:58 -- the packed OOBB register (bytes [0..1] position scale, [2..7] position x/y/z, [8] scale exponent, [9..11] scale
    // mantissas, [12..15] quaternion; the controls below pin that layout).
    rw::math::vpu::VectorIntrinsic mPackedBB;   // +0x00

    // h:80..84: dynamically initialised vperm controls (.bss on the console, written by the CRT initialisers 0x82C6C598..0x82C6C6E4).
    static const rw::math::vpu::VectorIntrinsic K_POS_EXP_PERMUTE;
    static const rw::math::vpu::VectorIntrinsic K_SCALE_EXP_PERMUTE;
    static const rw::math::vpu::VectorIntrinsic K_QUAT_PERMUTE;
    static const rw::math::vpu::VectorIntrinsic K_POSITION_PERMUTE;
    static const rw::math::vpu::VectorIntrinsic K_SCALE_PERMUTE;
};

} // namespace CgsGraphics
