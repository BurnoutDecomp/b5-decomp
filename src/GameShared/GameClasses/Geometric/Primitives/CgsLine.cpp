#include "GameShared/GameClasses/Geometric/Primitives/CgsLine.h"
#include "rw/math/vpu/vector3_operation.h"   // rw::math::vpu::IsValid(Vector3)

// CgsGeometric::Line::IsValid, ARTIST 0x82812370 (236 B), the one out-of-line copy: for each endpoint the SDK's IsValid(Vector3), i.e. three
// `vspltw` + `vcmpeqfp.` self-compares (a lane equals itself iff it is not NaN), the start point first and the end point only when it passed.

namespace CgsGeometric
{
    bool Line::IsValid() const
    {
        return rw::math::vpu::IsValid(mStart) && rw::math::vpu::IsValid(mEnd);
    }
}
