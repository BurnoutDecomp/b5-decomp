// DWARF _compile/BrnMathUnity.cpp lists eathread's kTimeoutImmediate before the math constants.
#include "SDKs/EATech/eathread/eathread.h"
#include "GameSource/Math/BrnMathUtils.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/math/vpu/matrix44affine_operation.h"
#include "rw/math/fpu/scalar_operation.h"

#define CGS_ARTIST_BRNMATHUTILS_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Math/BrnMathUtils.cpp"

namespace BrnMath
{
    // DWARF BrnMathUtils.cpp:48 (ARTIST 0x825405A0): lUp and lPosition are stored as they are, the other two rows are
    // the normalised cross products (0x82540828..0x82540938).
    Matrix44Affine BuildTransform(Vector3 lPosition, Vector3 lAt, Vector3 lUp)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lPosition), "RwMath::IsValid( lPosition )", CGS_ARTIST_BRNMATHUTILS_FILE, 50);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lAt), "RwMath::IsValid( lAt )", CGS_ARTIST_BRNMATHUTILS_FILE, 51);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lUp), "RwMath::IsValid( lUp )", CGS_ARTIST_BRNMATHUTILS_FILE, 52);
        CGS_ASSERT_AT(IsNormal(lAt), "IsNormal( lAt )", CGS_ARTIST_BRNMATHUTILS_FILE, 53);
        CGS_ASSERT_AT(IsNormal(lUp), "IsNormal( lUp )", CGS_ARTIST_BRNMATHUTILS_FILE, 54);
        CGS_ASSERT_AT(!rw::math::vpu::IsSimilar(lAt, lUp), "!RwMath::IsSimilar( lAt, lUp )",
                      CGS_ARTIST_BRNMATHUTILS_FILE, 55);

        Matrix44Affine lTransform;
        lTransform.SetY(lUp);
        lTransform.SetW(lPosition);
        lTransform.SetX(rw::math::vpu::Normalize(rw::math::vpu::Cross(lUp, lAt)));
        lTransform.SetZ(rw::math::vpu::Normalize(rw::math::vpu::Cross(lTransform.GetX(), lTransform.GetY())));

        CGS_ASSERT_AT(rw::math::vpu::IsOrthogonal3x3(lTransform), "RwMath::IsOrthogonal3x3( lTransform )",
                      CGS_ARTIST_BRNMATHUTILS_FILE, 64);
        CGS_ASSERT_AT(rw::math::vpu::IsNormal3x3(lTransform), "RwMath::IsNormal3x3( lTransform )",
                      CGS_ARTIST_BRNMATHUTILS_FILE, 65);

        return lTransform;
    }

    // DWARF BrnMathUtils.cpp:83 (ARTIST 0x82540AB8), local lPointCenterVector :93. A point on a face is outside.
    bool IsPointInsideBox(Vector3 lPoint, Matrix44Affine lBoxTransform, Vector3 lBoxDimensions)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsOrthogonal3x3(lBoxTransform),
                      "RwMath::IsOrthogonal3x3( lBoxTransform )", CGS_ARTIST_BRNMATHUTILS_FILE, 85);
        CGS_ASSERT_AT(IsNormal(lBoxTransform.XAxis()), "IsNormal( lBoxTransform.XAxis() )", CGS_ARTIST_BRNMATHUTILS_FILE, 86);
        CGS_ASSERT_AT(IsNormal(lBoxTransform.YAxis()), "IsNormal( lBoxTransform.YAxis() )", CGS_ARTIST_BRNMATHUTILS_FILE, 87);
        CGS_ASSERT_AT(IsNormal(lBoxTransform.ZAxis()), "IsNormal( lBoxTransform.ZAxis() )", CGS_ARTIST_BRNMATHUTILS_FILE, 88);
        CGS_ASSERT_AT(lBoxDimensions.X() >= 0.0f, "lBoxDimensions.X() >= 0.0f", CGS_ARTIST_BRNMATHUTILS_FILE, 89);
        CGS_ASSERT_AT(lBoxDimensions.Y() >= 0.0f, "lBoxDimensions.Y() >= 0.0f", CGS_ARTIST_BRNMATHUTILS_FILE, 90);
        CGS_ASSERT_AT(lBoxDimensions.Z() >= 0.0f, "lBoxDimensions.Z() >= 0.0f", CGS_ARTIST_BRNMATHUTILS_FILE, 91);

        Vector3 lPointCenterVector = lPoint - lBoxTransform.GetW();

        return rw::math::fpu::Abs(rw::math::vpu::Dot(lPointCenterVector, lBoxTransform.GetX())) < lBoxDimensions.X()
            && rw::math::fpu::Abs(rw::math::vpu::Dot(lPointCenterVector, lBoxTransform.GetY())) < lBoxDimensions.Y()
            && rw::math::fpu::Abs(rw::math::vpu::Dot(lPointCenterVector, lBoxTransform.GetZ())) < lBoxDimensions.Z();
    }
}
