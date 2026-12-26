#pragma once

// The vector constants of rw::physics (DWARF ps3constants.h:174..:199 lists the PS3 set; names and order are that header's).
// Every ARTIST unit that includes the library holds this run of nine, for example at 0x8208F780..0x8208F810: the ones the header
// bodies name. The solvers' unit holds the whole set at 0x82181650..0x821817CF, in this order. The first two swizzles are named by what they select; ARTIST holds Z X Y before Y Z X.

#include "types.hpp"

namespace rw
{
namespace physics
{
    static const CGS_ALIGN(16) u32 Select_1000[4]       = { 0xFFFFFFFFu, 0x00000000u, 0x00000000u, 0x00000000u };
    static const CGS_ALIGN(16) u32 Select_1110[4]       = { 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0x00000000u };
    static const CGS_ALIGN(16) u32 Swizzle_ZXYW[4]      = { 0x08090A0B, 0x00010203, 0x04050607, 0x0C0D0E0F };
    static const CGS_ALIGN(16) u32 Swizzle_YZXW[4]      = { 0x04050607, 0x08090A0B, 0x00010203, 0x0C0D0E0F };
    static const CGS_ALIGN(16) u32 Swizzle_XYZX[4]      = { 0x00010203, 0x04050607, 0x08090A0B, 0x00010203 };
    static const CGS_ALIGN(16) u32 Swizzle_Z0Z1X1W0[4]  = { 0x08090A0B, 0x18191A1B, 0x10111213, 0x0C0D0E0F };
    static const CGS_ALIGN(16) u32 Swizzle_Y0Y1Z1W0[4]  = { 0x04050607, 0x14151617, 0x18191A1B, 0x0C0D0E0F };
    static const CGS_ALIGN(16) u32 Swizzle_Z0W0Y1X1[4]  = { 0x08090A0B, 0x0C0D0E0F, 0x14151617, 0x10111213 };
    static const CGS_ALIGN(16) u32 Swizzle_X0Y0Z1X1[4]  = { 0x00010203, 0x04050607, 0x18191A1B, 0x10111213 };
    static const CGS_ALIGN(16) u32 Permute_0X0Y1X1Y[4]  = { 0x00010203, 0x04050607, 0x10111213, 0x14151617 };
    static const CGS_ALIGN(16) u32 Combine_X0X0X0X1[4]  = { 0x00010203, 0x00010203, 0x00010203, 0x10111213 };
    static const CGS_ALIGN(16) u32 Combine_Y0Y0Y0Y1[4]  = { 0x04050607, 0x04050607, 0x04050607, 0x14151617 };
    static const CGS_ALIGN(16) u32 Combine_Z0Z0Z0Z1[4]  = { 0x08090A0B, 0x08090A0B, 0x08090A0B, 0x18191A1B };
    static const CGS_ALIGN(16) u32 Combine_X1X0X0X1[4]  = { 0x10111213, 0x00010203, 0x00010203, 0x10111213 };
    static const CGS_ALIGN(16) u32 Combine_X0Y0Z0X1[4]  = { 0x00010203, 0x04050607, 0x08090A0B, 0x10111213 };
    static const CGS_ALIGN(16) u32 Combine_X0Y0Z0Y1[4]  = { 0x00010203, 0x04050607, 0x08090A0B, 0x14151617 };
    static const CGS_ALIGN(16) u32 Combine_X0Y0Z0Z1[4]  = { 0x00010203, 0x04050607, 0x08090A0B, 0x18191A1B };
    static const CGS_ALIGN(16) u32 Transpo_Z0W0W1W1[4]  = { 0x08090A0B, 0x0C0D0E0F, 0x1C1D1E1F, 0x1C1D1E1F };
    static const CGS_ALIGN(16) f32 Identity_R0[4]       = { 1.0f, 0.0f, 0.0f, 0.0f };
    static const CGS_ALIGN(16) f32 Identity_R2[4]       = { 0.0f, 0.0f, 1.0f, 0.0f };
    static const CGS_ALIGN(16) u32 NegativeZero[4]      = { 0x80000000u, 0x80000000u, 0x80000000u, 0x80000000u };
    static const CGS_ALIGN(16) u32 Friction_Filters[4]  = { 0x7F7FFFFFu, 0x00000000u, 0x00000000u, 0x7F7FFFFFu };
    static const CGS_ALIGN(16) f32 Tolerance_Normal[4]  = { 0.0001f, 0.0001f, 0.0001f, 0.0001f };
    static const CGS_ALIGN(16) f32 OneHalf[4]           = { 0.5f, 0.5f, 0.5f, 0.5f };
}
}
