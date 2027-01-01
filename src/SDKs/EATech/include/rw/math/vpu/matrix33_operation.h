#pragma once

#include "SDKs/EATech/include/rw/math/vpu/detail/vector_intrinsic_operation_inline.h"   // _asmReciprocal
#include "SDKs/EATech/include/rw/math/vpu/matrix33.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/vector_intrinsic_operation_inline.h"   // _asmReciprocal

// rwmath vpu/matrix33_operation.h: the Matrix33 product. DecFIGS declares `Matrix33 Mult(Matrix33, Matrix33)` in
// detail/matrix33_operation_platform_inline.h:65 (the platform body) and `Matrix33 operator*(Matrix33, Matrix33)` in
// detail/matrix33_operation_inline.h:571 (a forward to Mult); rwmath 1.02.00 vpu/matrix33_operation.h declares the
// operator `inline __attribute__ ((always_inline))`, the GCC spelling of a forced inline, so both are
// `__forceinline` here as Matrix44's Mult / operator* are (detail/matrix44_operation_platform_inline.h).

namespace rw
{
namespace math
{
namespace vpu
{

// matrix33_operation_platform_inline.h:24 (DWARF _compile/BrnPhysicsUnity2.cpp: `Mult(const Vector3 v, const Matrix33& m)`,
// locals tmp / xSplat / ySplat / zSplat / result, VectorIntrinsic, header lines :25 / :26): the row vector v times m, the
// three lanes of v broadcast over the rows of m, a vmulfp then two vmaddfp. ARTIST CalculateWeightTransfer inlines it at
// 0x825F9EF8..0x825F9F0C (vspltw 0 / 1 / 2 of the acceleration, vmulfp128 of the first row, vmaddfp of the second and
// third); the PS3 line table gives matrix33_operation_platform_inline.h:28..:34 for it. The rows come first in each product.
__forceinline Vector3 Mult(Vector3::InParam v, Matrix33::InParam m)
{
    VectorIntrinsic tmp, xSplat, ySplat, zSplat, result;

    xSplat = __vspltw(v.mV, 0);
    ySplat = __vspltw(v.mV, 1);
    zSplat = __vspltw(v.mV, 2);
    tmp = __vmulfp(m.xAxis.mV, xSplat);
    tmp = __vmaddfp(m.yAxis.mV, ySplat, tmp);
    result = __vmaddfp(m.zAxis.mV, zSplat, tmp);
    return Vector3(result);
}

// In the DWARF call list of PlaceOnTrackManager::GetValuesForCarSelect: the vector through the three rows, as Mult.
// ARTIST expands it at 0x822D35F4..0x822D3608 and keeps no copy.
__forceinline Vector3 Transform(Vector3::InParam v, Matrix33::InParam m)
{
    return Mult(v, m);
}

// DecFIGS detail/matrix33_operation_inline.h `Vector3 operator*(Vector3, Matrix33)` (in the call list of BrnGui::MapTransform::
// WorldToDevice, _compile/BrnGuiCustomRendererUnity.cpp:4215): a forward to Mult(Vector3, Matrix33), as the matrix product's is.
__forceinline Vector3 operator*(Vector3::InParam v, Matrix33::InParam m)
{
    return Mult(v, m);
}

// Each row of the result is that row of m through Mult(Vector3, Matrix33), as Matrix44's product is (detail/
// matrix44_operation_platform_inline.h). DecFIGS (:65) shows another body for the PS3: locals bX / bY / bZ, row0..row2 and one
// xSplat / ySplat / zSplat block a row. No spelling of that body gives ARTIST's order, so this form is read from ARTIST alone. ARTIST BrnGui::MapTransform::SetZoomedViewportRect 0x824506A8..0x8245070C is exact in this
// form (the rows are values: the first row's splats and products finish before the other two start); OnlineSelectRoute::
// PlaceCursorOnLandmark 0x8248F598..0x8248F604 multiplies a rect space by smm33DeviceSpace 0x82FB3050 the same way.
__forceinline Matrix33 Mult(Matrix33::InParam m, Matrix33::InParam b)
{
    return Matrix33(Mult(m.xAxis, b), Mult(m.yAxis, b), Mult(m.zAxis, b));
}

__forceinline Matrix33 operator*(Matrix33::InParam a, Matrix33::InParam b)
{
    return Mult(a, b);
}

// Transpose: DecFIGS detail/matrix33_operation_platform_inline.h:78 (locals x / y / z at :80, temp0..temp3 at :81;
// _compile/BrnMathUnity.cpp:413). The body: two high and two low word merges (xAxis with zAxis, yAxis with
// itself), then one merge per output row. always_inline in the SDK.
__forceinline Matrix33 Transpose(Matrix33::InParam m)
{
    VectorIntrinsic x, y, z;
    {
        const VectorIntrinsic temp0 = __vmrghw(m.xAxis.mV, m.zAxis.mV);
        const VectorIntrinsic temp1 = __vmrghw(m.yAxis.mV, m.yAxis.mV);
        const VectorIntrinsic temp2 = __vmrglw(m.xAxis.mV, m.zAxis.mV);
        const VectorIntrinsic temp3 = __vmrglw(m.yAxis.mV, m.yAxis.mV);
        x = __vmrghw(temp0, temp1);
        y = __vmrglw(temp0, temp1);
        z = __vmrghw(temp2, temp3);
    }
    return Matrix33(Vector3(x), Vector3(y), Vector3(z));   // as Inverse below: ARTIST Frustum::CalcVertices 0x82840DF8
}

// Inverse(Matrix33, VecFloat&): DecFIGS detail/matrix33_operation_platform_inline.h:162 (locals d / x / y / z :164..:167; the :168
// block holds temp_inverse_crossYZ / crossZX / crossXY, one crossV1..crossV3 block for each, the transpose's temp0..temp3 and the
// two-step reciprocal, _compile/BrnGuiCustomRendererUnity.cpp:4406). ARTIST BrnGui::MapTransform::MakeTransform
// 0x824435D4..0x82443674: three YZX cross products (vpermwi128 0x63, vmulfp128, vnmsubfp), vmsum3fp128 of the first row with
// Y x Z, vrefp with two Newton steps, the word merges of the cofactor rows and one vmulfp128 of each by the reciprocal.
__forceinline Matrix33 Inverse(Matrix33::InParam m, VecFloat& determinant)
{
    VectorIntrinsic d, x, y, z;
    {
        VectorIntrinsic temp_inverse_crossYZ, temp_inverse_crossZX, temp_inverse_crossXY;
        VectorIntrinsic temp_inverse_x, temp_inverse_y, temp_inverse_z;
        {
            const VectorIntrinsic crossV1 = __vpermwi(m.yAxis.mV, 0x63);
            const VectorIntrinsic crossV2 = __vpermwi(m.zAxis.mV, 0x63);
            const VectorIntrinsic crossV3 = __vnmsubfp(crossV1, m.zAxis.mV, __vmulfp(m.yAxis.mV, crossV2));
            temp_inverse_crossYZ = __vpermwi(crossV3, 0x63);
        }
        {
            const VectorIntrinsic crossV1 = __vpermwi(m.zAxis.mV, 0x63);
            const VectorIntrinsic crossV2 = __vpermwi(m.xAxis.mV, 0x63);
            const VectorIntrinsic crossV3 = __vnmsubfp(crossV1, m.xAxis.mV, __vmulfp(m.zAxis.mV, crossV2));
            temp_inverse_crossZX = __vpermwi(crossV3, 0x63);
        }
        {
            const VectorIntrinsic crossV1 = __vpermwi(m.xAxis.mV, 0x63);
            const VectorIntrinsic crossV2 = __vpermwi(m.yAxis.mV, 0x63);
            const VectorIntrinsic crossV3 = __vnmsubfp(crossV1, m.yAxis.mV, __vmulfp(m.xAxis.mV, crossV2));
            temp_inverse_crossXY = __vpermwi(crossV3, 0x63);
        }
        d = __vmsum3fp(m.xAxis.mV, temp_inverse_crossYZ);
        {
            const VectorIntrinsic temp0 = __vmrghw(temp_inverse_crossYZ, temp_inverse_crossXY);
            const VectorIntrinsic temp1 = __vmrghw(temp_inverse_crossZX, temp_inverse_crossZX);
            const VectorIntrinsic temp2 = __vmrglw(temp_inverse_crossYZ, temp_inverse_crossXY);
            const VectorIntrinsic temp3 = __vmrglw(temp_inverse_crossZX, temp_inverse_crossZX);
            temp_inverse_x = __vmrghw(temp0, temp1);
            temp_inverse_y = __vmrglw(temp0, temp1);
            temp_inverse_z = __vmrghw(temp2, temp3);
        }
        {
            const VectorIntrinsic splattedAxis = __vspltw(d, 0);
            const VectorIntrinsic reciprocal = _asmReciprocal(splattedAxis);
            x = __vmulfp(temp_inverse_x, reciprocal);
            y = __vmulfp(temp_inverse_y, reciprocal);
            z = __vmulfp(temp_inverse_z, reciprocal);
        }
    }
    determinant = VecFloat(d);
    return Matrix33(Vector3(x), Vector3(y), Vector3(z));
}

// Inverse(Matrix33): DecFIGS detail/matrix33_operation_inline.h:200 (local determinant :202), the form above with the
// determinant dropped.
__forceinline Matrix33 Inverse(Matrix33::InParam m)
{
    VecFloat determinant;
    return Inverse(m, determinant);
}

// IsValid(Matrix33): DecFIGS detail/matrix33_operation_inline.h:32 (no locals; the _compile entry
// BrnPhysicsUnity2.cpp:14828 lists it with none). The body tests the three rows through IsValid(Vector3)
// and is always_inline in the SDK; ARTIST keeps no out-of-line copy.
__forceinline bool IsValid(Matrix33::InParam a)
{
    return IsValid(a.xAxis) && IsValid(a.yAxis) && IsValid(a.zAxis);
}

// Subtract / SelfSubtract: DecFIGS detail/matrix33_operation_inline.h:145 / :159 (always_inline in the SDK; each row
// goes through Subtract(Vector3, Vector3)).
__forceinline Matrix33 Subtract(Matrix33::InParam a, Matrix33::InParam b)
{
    return Matrix33(Subtract(a.xAxis, b.xAxis),
                    Subtract(a.yAxis, b.yAxis),
                    Subtract(a.zAxis, b.zAxis));
}

// Mult(Matrix33, VecFloat) and its compound form, both in the DWARF call list of DirectionPreservingSLerp(Matrix33)
// (ARTIST 0x822057D4..0x822057DC expands them).
__forceinline Matrix33 Mult(Matrix33::InParam m, VecFloat::InParam a)
{
    return Matrix33(Mult(m.xAxis, a), Mult(m.yAxis, a), Mult(m.zAxis, a));
}

// DecFIGS _compile/BrnEffectsUnity.cpp `Matrix33 operator*(const Matrix33&, VecFloat)`, a forward to Mult. ARTIST
// BrnDebrisRenderer::RenderDebrisArray 0x8228B8C8..0x8228B950 expands it.
__forceinline Matrix33 operator*(Matrix33::InParam m, VecFloat::InParam a)
{
    return Mult(m, a);
}

// ARTIST 0x822057D4..0x822057DC.
__forceinline Matrix33& operator*=(Matrix33& m, VecFloat::InParam a)
{
    m = Mult(m, a);
    return m;
}

// DecFIGS matrix33_operation_inline.h:159; always_inline in the SDK, ARTIST keeps no out-of-line copy.
__forceinline void SelfSubtract(Matrix33& a, Matrix33::InParam b)
{
    a = Subtract(a, b);
}

// DecFIGS detail/matrix33_operation_inline.h:28 `bool operator!=(Matrix33, Matrix33)`: row by row through Vector3's operator, stopping
// at the first row that differs. ARTIST BrnGui::SetMaskRect 0x82450C14..0x82450C9C inlines it (vrlimi128 x into w, vcmpeqfp., per row).
__forceinline bool operator!=(Matrix33::InParam a, Matrix33::InParam b)
{
    return a.xAxis != b.xAxis || a.yAxis != b.yAxis || a.zAxis != b.zAxis;
}

// GetNormalError: DecFIGS detail/matrix33_operation_platform_inline.h:39 (locals one :41, errorVec :42, error :45;
// _compile/BrnMathUnity.cpp:538): the squared length error of the three rows, `one` the splat 1.0f (vspltisw 1 then
// vcfsx 0; ARTIST DeformableObject::UpdateWheels 0x82625FA0.. builds it that way). always_inline in the SDK.
__forceinline VecFloat GetNormalError(Matrix33::InParam matrix)
{
    VecFloat one(__vcfsx(__vspltisw(1), 0));
    Vector3 errorVec(MagnitudeSquared(matrix.xAxis) - one,
                     MagnitudeSquared(matrix.yAxis) - one,
                     MagnitudeSquared(matrix.zAxis) - one);
    VecFloat error = MagnitudeSquared(errorVec);
    return error;
}

// GetOrthogonalError: DecFIGS detail/matrix33_operation_inline.h:51 (locals identity :53, result :56, errorVec :59,
// error :63; _compile/BrnMathUnity.cpp:392): the squared error of matrix * transpose(matrix) against the identity.
// always_inline in the SDK. ARTIST UpdateWheels 0x82625E40..0x82625F30: the transpose merges, the three-row product
// (vmulfp / vmaddfp), vsubfp against the identity rows, three vmsum3fp128 and one more over the packed result.
// The rows of the result are read as members: the DWARF bodies that expand this list no XAxis() (see IsOrthogonal3x3's block comment).
__forceinline VecFloat GetOrthogonalError(Matrix33::InParam matrix)
{
    Matrix33 identity;
    identity.SetIdentity();

    Matrix33 result = Mult(matrix, Transpose(matrix));
    SelfSubtract(result, identity);

    Vector3 errorVec(MagnitudeSquared(result.xAxis),
                     MagnitudeSquared(result.yAxis),
                     MagnitudeSquared(result.zAxis));

    VecFloat error = MagnitudeSquared(errorVec);
    return error;
}

}
}
}
