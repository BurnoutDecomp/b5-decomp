#include "GameShared/GameClasses/Geometric/Primitives/CgsHermiteSpline.h"

namespace CgsGeometric
{
    // The Hermite basis (DWARF CgsHermiteSpline.h:68) and its derivative (:69), the first two start-up constants of the
    // geometry unity: ARTIST 0x82C6D550 fills 0x83039270 and 0x82C6D610 fills 0x83039230.
    const rw::math::vpu::Matrix44 HermiteSpline::kBasis(
         2.0f, -2.0f,  1.0f,  1.0f,
        -3.0f,  3.0f, -2.0f, -1.0f,
         0.0f,  0.0f,  1.0f,  0.0f,
         1.0f,  0.0f,  0.0f,  0.0f);

    const rw::math::vpu::Matrix44 HermiteSpline::kTangentBasis(
         0.0f,  0.0f,  0.0f,  0.0f,
         6.0f, -6.0f,  3.0f,  3.0f,
        -6.0f,  6.0f, -4.0f, -2.0f,
         0.0f,  0.0f,  1.0f,  0.0f);
}
