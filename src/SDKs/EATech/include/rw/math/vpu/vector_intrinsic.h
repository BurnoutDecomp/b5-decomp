#pragma once

#include "types.hpp"
#include <vectorintrinsics.h>

// Native rwmath register storage. The genuine XDK intrinsic has16-byte size and
// alignment and provides x/y/z/w, v[4] and u[4] views; an aligned scalar aggregate
// does not have its parameter/return convention. VectorIntrinsicInParam is a
// vector value, as required at native register boundaries.
namespace rw
{
namespace math
{
namespace vpu
{
    typedef __vector4 VectorIntrinsic;
    typedef const VectorIntrinsic VectorIntrinsicInParam;
    typedef VectorIntrinsic Vector4Intrinsic_32;
    typedef VectorIntrinsicInParam Vector4Intrinsic_32_InParam;

    namespace detail
    {
        union VectorIntrinsicUnion
        {
            uint32_t        scalarUInt[4];
            float           scalarFloat[4];
            VectorIntrinsic vector;
        };

        // DecFIGS vector_intrinsic.h:30 / :21: sqrt(2) in every lane (ARTIST 0x821814F0) and the (-1, -1, -1, 0) lane mask (0x8327F130).
        extern const VectorIntrinsic gSqrt2s;
        extern const VectorIntrinsic gXYZMask;

        // DecFIGS vector_intrinsic.h:25..28: the unit axis registers. ARTIST holds them in the rwmath
        // library's .rdata, 0x82181500 (1,0,0,0), 0x82181510 (0,1,0,0), 0x82181520 (0,0,1,0),
        // 0x82181530 (0,0,0,1), and Matrix44::SetIdentity loads them (Debug3DImmediateRender::
        // SetProjectionMode 0x8281B9F0..0x8281BA6C).
        extern const VectorIntrinsic gIVector;
        extern const VectorIntrinsic gJVector;
        extern const VectorIntrinsic gKVector;
        extern const VectorIntrinsic gLVector;

        // DecFIGS vector_intrinsic.h:37: the vperm controls of the runtime-lane swizzle store; entry
        // D * 4 + S copies lane S of the second operand into lane D of the first. ARTIST holds the table
        // at 0x8327F140 (.bss, filled by the rwmath dynamic initialiser 0x82C74120) and every
        // VecFloatRefIndex store indexes it (InterpedParam3::Construct 0x8259CD30).
        extern const VectorIntrinsic gSwizzleStoreConstants[16];

        // DecFIGS vector_intrinsic.h: {0, ~0}, the register a bool selects (ARTIST 0x8327F240, filled by 0x82C74368), and the
        // three sign masks QuaternionFromMatrix33 xors (0x8327F120 / 0x8327F100 / 0x8327F0F0).
        extern const VectorIntrinsic gBooleanConstants[2];
        extern const VectorIntrinsic gQuatFromMat_xSigns;
        extern const VectorIntrinsic gQuatFromMat_ySigns;
        extern const VectorIntrinsic gQuatFromMat_zSigns;

        // DecFIGS vector_intrinsic.h:22 / :23 (extern const VectorIntrinsic, .bss on the console): the vperm
        // controls that gather each lane's most significant byte into the low word, read by CompAnyTrue /
        // CompAllTrue. ARTIST holds them at 0x8327F0E0 (V3, splat 0x00040808, written by the dynamic
        // initialiser 0x82C740F0) and 0x8327F110 (V4, splat 0x0004080C, written by 0x82C740C0).
        extern const VectorIntrinsic gGatherMostSignificantBytesV3;
        extern const VectorIntrinsic gGatherMostSignificantBytesV4;

        // DecFIGS vector_intrinsic.h gBooleanConstants[2]: all zeros, then all ones, the rows the Mask4(bool, bool, bool, bool)
        // constructor picks. ARTIST holds the pair at 0x8327F240 (.bss, filled by the dynamic initialiser 0x82C74368).
        extern const VectorIntrinsic gBooleanConstants[2];
    }
}
}
}
