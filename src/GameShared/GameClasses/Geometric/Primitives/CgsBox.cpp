#include "GameShared/GameClasses/Geometric/Primitives/CgsBox.h"

#include "GameShared/GameClasses/Numeric/CgsVectorUtilities.h"   // CgsNumeric::IsRightHanded
#include "rw/math/vpu/vector3_operation.h"
#include "rw/math/vpu/vector4_operation.h"
#include "rw/math/vpu/matrix44affine_operation.h"                // IsOrthogonal3x3 / IsNormal3x3

// DecFIGS places Box::IsValid in CgsBox.h (:119). It stays in this file so that Box::Set, an inline of that header, does not carry
// it into every includer.

namespace CgsGeometric
{
    // ARTIST 0x825BEB80. DWARF local lbIsValid :119; its call list names every test below. All of them are evaluated: ARTIST
    // folds the results with `and` at 0x825BEF68..0x825BEF90. The tolerance is 0.1f (0x82004014).
    bool Box::IsValid() const
    {
        bool lbIsValid = true;
        lbIsValid &= rw::math::vpu::IsValid(mDimensionsAndFatness.GetVector3());
        lbIsValid &= rw::math::vpu::IsValid(VecFloat(mDimensionsAndFatness.GetPlus()));
        lbIsValid &= rw::math::vpu::IsValid(mTransform);
        lbIsValid &= rw::math::vpu::IsOrthogonal3x3(mTransform, 0.1f);
        lbIsValid &= rw::math::vpu::IsNormal3x3(mTransform, 0.1f);
        lbIsValid &= CgsNumeric::IsRightHanded(mTransform).GetBool();
        return lbIsValid;
    }
}
