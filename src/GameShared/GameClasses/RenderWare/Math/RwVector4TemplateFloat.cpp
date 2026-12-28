#include "RwMathVectorTemplates.h"

namespace rw { namespace math { namespace fpu {
template <>
Vector4Template<float>::Vector4Template(float lfX, float lfY, float lfZ, float lfW)
    : x(lfX),
      y(lfY),
      z(lfZ),
      w(lfW)
{
}
} } }
