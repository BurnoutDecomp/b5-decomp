#ifndef CGS_MASK_OPERATIONS_H
#define CGS_MASK_OPERATIONS_H

// CgsNumeric's vector mask tests. DWARF GameShared/GameClasses/Numeric/CgsMaskOperations.h:34 / :48.

#include "rw/math/vpu/types.h"

namespace CgsNumeric
{
    // DWARF :34 (the PS3 line table puts its compare on :38). True unless all four lanes compare equal to zero.
    inline bool ConvertVecToBool(rw::math::vpu::VectorIntrinsicInParam lVector)
    {
        return !rw::math::vpu::_asmIsEqualV4(lVector, __vspltisw(0));
    }

    // DWARF :48. True when every lane of a compare mask is set: the most significant byte of each lane is gathered into one
    // word and compared with all ones (ARTIST IsInsideSectionFast 0x827686E8..0x82768708: the ones are the complement of the
    // zero register, vperm through 0x8327F110, vcmpequw, then the zero test above).
    inline bool VecAllTrue(rw::math::vpu::VectorIntrinsicInParam lVector)
    {
        return ConvertVecToBool(__vcmpequw(__vperm(lVector, lVector, rw::math::vpu::detail::gGatherMostSignificantBytesV4),
                                           __vnor(__vspltisw(0), __vspltisw(0))));
    }
}

#endif
