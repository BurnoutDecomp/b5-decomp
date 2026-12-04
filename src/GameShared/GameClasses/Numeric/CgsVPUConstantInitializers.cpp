#include "types.hpp"
#include "GameShared/GameClasses/Numeric/CgsVPUConstantInitializers.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsNumeric::CreateFloatVector   @ 0x8289CE20 (DWARF CgsVPUConstantInitializers.cpp:94)
//   CgsNumeric::CreateIntegerVector @ 0x8289CDE0 (DWARF CgsVPUConstantInitializers.cpp:39)
//
// Two helpers that assemble a 128-bit VMX register from scalar arguments by storing the scalars
// to a 16-byte stack slot and reloading it with lvx128 into v1, the return register: DWARF
// declares both as returning `VectorIntrinsicUnion::VectorIntrinsic`.
//
//   CreateFloatVector:   stfs f1 to all four lanes, then lvx128 v1  -> splat(f1)
//   CreateIntegerVector: stw  r3,r4,r5,r6 to the four lanes         -> pack(r3..r6)

namespace CgsNumeric
{
    VectorIntrinsic CreateIntegerVector(u32 luX, u32 luY, u32 luZ, u32 luW)
    {
        rw::math::vpu::detail::VectorIntrinsicUnion lUnion;
        lUnion.scalarUInt[0] = luX;
        lUnion.scalarUInt[1] = luY;
        lUnion.scalarUInt[2] = luZ;
        lUnion.scalarUInt[3] = luW;
        return lUnion.vector;
    }

    VectorIntrinsic CreateFloatVector(f32 lfValue)
    {
        rw::math::vpu::detail::VectorIntrinsicUnion lUnion;
        lUnion.scalarFloat[0] = lfValue;
        lUnion.scalarFloat[1] = lfValue;
        lUnion.scalarFloat[2] = lfValue;
        lUnion.scalarFloat[3] = lfValue;
        return lUnion.vector;
    }
}
