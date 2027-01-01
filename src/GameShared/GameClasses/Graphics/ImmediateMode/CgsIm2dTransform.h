#pragma once

#include "rw/math/vpu/types.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT_AT
#include "SDKs/EATech/include/rw/math/vpl/vec_operation.h"
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"   // rw::math::fpu::Matrix33Template<float> (aspect-correction matrix)

// The two asserts of Transform name this header (0x82038770).
#ifndef CGS_ARTIST_CGSIM2DTRANSFORM_H_FILE
#define CGS_ARTIST_CGSIM2DTRANSFORM_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/CgsIm2dTransform.h"
#endif

// CgsGraphics::Im2dTransform - the screen-space transform an Im2d batch is rendered
// through: an origin + right/up basis (packed as Vector4s) plus a colour shift/scale.
// Layout/method set from the DecFIGS DWARF (CgsIm2dTransform.h). TransformByAspectRatio
// folds the current display aspect ratio into the transform in place.
namespace CgsGraphics
{
    // DecFIGS CgsIm2dTransform.h:228..:230, defined in CgsIm2dTransform.cpp (ARTIST 0x83011150, 0x830110D0, 0x83011160).
    extern rw::math::vpu::VectorIntrinsic KV_IM2DTRANSFORMPERMUTECONST_LHSRIGHT;
    extern rw::math::vpu::VectorIntrinsic KV_IM2DTRANSFORMPERMUTECONST_LHSUP;
    extern rw::math::vpu::VectorIntrinsic KV_IM2DTRANSFORMPERMUTECONST_LHSOUTRIGHTUP;

    struct Im2dTransform
    {
        typedef rw::math::fpu::Matrix33Template<float> Matrix33;

        rw::math::vpu::Vector4 mOriginXYZ;
        rw::math::vpu::Vector4 mRightUp;
        rw::math::vpu::Vector4 mColourShift;
        rw::math::vpu::Vector4 mColourScale;

        // DecFIGS CgsIm2dTransform.h:116 and BrnGuiFlaptUnity.cpp:1039.
        // ARTIST 0x8246F884–0x8246F8A4 expands the four Vector4 assignments.
        Im2dTransform& operator=(const Im2dTransform& lOther)
        {
            mOriginXYZ = lOther.mOriginXYZ;
            mRightUp = lOther.mRightUp;
            mColourShift = lOther.mColourShift;
            mColourScale = lOther.mColourScale;
            return *this;
        }

        // DecFIGS CgsIm2dTransform.h:56 `Construct(Vector2 lOrigin, Vector2 lRight, Vector2 lUp, float lrZ, Vector4 lColourShift,
        // Vector4 lColourScale)`, header-inline: ARTIST holds no out-of-line copy (the universe has no function of the name)
        // and expands it in SatNavRenderer::UpdateRendererTransform 0x8245F4D8. The PS3 line table expands it at
        // CgsIm2dTransform.h:159..:162, one statement per member in this order; the right / up pair is the lane-reference
        // Vector4 constructor DWARF lists as Vector4<VectorAxisX, VectorAxisY, VectorAxisX, VectorAxisY>.
        void Construct(const rw::math::vpu::Vector2 lOrigin, const rw::math::vpu::Vector2 lRight,
                       const rw::math::vpu::Vector2 lUp, const float lrZ,
                       const rw::math::vpu::Vector4 lColourShift, const rw::math::vpu::Vector4 lColourScale)
        {
            mOriginXYZ = rw::math::vpu::Vector4(lOrigin.GetX(), lOrigin.GetY(), lrZ, 0.0f);
            mRightUp = rw::math::vpu::Vector4(lRight.GetX(), lRight.GetY(), lUp.GetX(), lUp.GetY());
            mColourShift = lColourShift;
            mColourScale = lColourScale;
        }

        // DecFIGS CgsIm2dTransform.h:83 (PS3 lines :88, :89): the basis rows, then the origin row with its z lane kept.
        void SetTransform(const Matrix33& lSrc)
        {
            mRightUp = rw::math::vpu::Vector4(lSrc.GetX().GetX(), lSrc.GetX().GetY(), lSrc.GetY().GetX(), lSrc.GetY().GetY());
            mOriginXYZ = rw::math::vpu::Vector4(lSrc.GetZ().GetX(), lSrc.GetZ().GetY(), mOriginXYZ.GetZ(), 0.0f);
        }

        // DecFIGS CgsIm2dTransform.h:96, locals :201..:211, asserts :206 and :219 (0x82038770). ARTIST expands it at
        // 0x823DB468..0x823DB628 and 0x827F99A0..0x827F9B88. mRightUp holds {m00, m10, m01, m11}. ARTIST holds no
        // out-of-line copy and the XDK keeps it out of line under plain `inline`: __forceinline, as in CgsBitArray.h.
        __forceinline void Transform(const Matrix33& lMatrix, Im2dTransform& lOutTransform) const
        {
            Matrix33 lSrc;
            Matrix33 lTrans;     // DWARF :203 and :204; nothing reads them
            Matrix33 lInverse;
            CGS_ASSERT_AT(IsValid(lMatrix), "IsValid(lMatrix)", CGS_ARTIST_CGSIM2DTRANSFORM_H_FILE, 206);
            const float a = mRightUp.GetX();
            const float b = mRightUp.GetY();
            const float c = mRightUp.GetZ();
            const float d = mRightUp.GetW();
            lSrc.SetX(rw::math::fpu::Vector3Template<float>(a, c, 0.0f));
            lSrc.SetY(rw::math::fpu::Vector3Template<float>(b, d, 0.0f));
            lSrc.SetZ(rw::math::fpu::Vector3Template<float>(mOriginXYZ.GetX(), mOriginXYZ.GetY(), 1.0f));
            lSrc = lSrc * lMatrix;
            CGS_ASSERT_AT(IsValid(lSrc), "IsValid(lSrc)", CGS_ARTIST_CGSIM2DTRANSFORM_H_FILE, 219);
            lOutTransform.mColourShift = mColourShift;
            lOutTransform.mColourScale = mColourScale;
            lOutTransform.SetTransform(lSrc);
        }

        // DecFIGS CgsIm2dTransform.h:108, ARTIST 0x823DB448: folds the display's aspect ratio into the transform in place.
        void TransformByAspectRatio() { Transform(mgAspectRatioCorrection, *this); }
        static void SetAspectCorrectionMatrix(const Matrix33& lAspectRatioCorrection);

        // DecFIGS CgsIm2dTransform.h:103, locals :276..:314, stores :319..:322: this transform placed under lLhs.
        // ARTIST expands it in MovieClipInstance::Render 0x82471C50..0x82471CCC.
        __forceinline void Transform(const Im2dTransform& lLhs, Im2dTransform& lOutTransform) const
        {
            using namespace rw::math::vpl;

            const VectorIntrinsic lvLhsRightUp = lLhs.mRightUp.GetVector();
            const VectorIntrinsic lvRightUp = mRightUp.GetVector();
            const VectorIntrinsic lvLhsRight = VecPermute(lvLhsRightUp, VecGetZero(), KV_IM2DTRANSFORMPERMUTECONST_LHSRIGHT);
            const VectorIntrinsic lvLhsUp = VecPermute(lvLhsRightUp, VecGetZero(), KV_IM2DTRANSFORMPERMUTECONST_LHSUP);

            const VectorIntrinsic lvRX = VecSplat_Word<0>(lvRightUp);
            const VectorIntrinsic lvRY = VecSplat_Word<1>(lvRightUp);
            const VectorIntrinsic lvUX = VecSplat_Word<2>(lvRightUp);
            const VectorIntrinsic lvUY = VecSplat_Word<3>(lvRightUp);
            const VectorIntrinsic lvRXTimesRight = VecMult(lvRX, lvLhsRight);
            const VectorIntrinsic lvRYTimesUp = VecMult(lvRY, lvLhsUp);
            const VectorIntrinsic lvUXTimesRight = VecMult(lvUX, lvLhsRight);
            const VectorIntrinsic lvUYTimesUp = VecMult(lvUY, lvLhsUp);
            const VectorIntrinsic lvNewRight = VecAdd(lvRXTimesRight, lvRYTimesUp);
            const VectorIntrinsic lvNewUp = VecAdd(lvUXTimesRight, lvUYTimesUp);
            const VectorIntrinsic lvOutRightUp = VecPermute(lvNewRight, lvNewUp, KV_IM2DTRANSFORMPERMUTECONST_LHSOUTRIGHTUP);

            const VectorIntrinsic lvOriginX = VecSplat_Word<0>(mOriginXYZ.GetVector());
            const VectorIntrinsic lvOriginY = VecSplat_Word<1>(mOriginXYZ.GetVector());
            const VectorIntrinsic lvXTimesRight = VecMult(lvOriginX, lvLhsRight);
            const VectorIntrinsic lvYTimesUp = VecMult(lvOriginY, lvLhsUp);
            const VectorIntrinsic lvOutOrigin = VecAdd(VecAdd(lvXTimesRight, lvYTimesUp), lLhs.mOriginXYZ.GetVector());
            const VectorIntrinsic lvOutColourScale = VecMult(mColourScale.GetVector(), lLhs.mColourScale.GetVector());
            const VectorIntrinsic lvOutColourShift = VecAdd(mColourShift.GetVector(), lLhs.mColourShift.GetVector());

            lOutTransform.mRightUp.SetVector(lvOutRightUp);
            lOutTransform.mOriginXYZ.SetVector(lvOutOrigin);
            lOutTransform.mColourScale.SetVector(lvOutColourScale);
            lOutTransform.mColourShift.SetVector(lvOutColourShift);
        }

        // ARTIST830112D0 and83011090; native callers use these shared transforms.
        static const Im2dTransform& GetDefault() { return mgDefault; }
        static const Im2dTransform& GetIdentity() { return mgIdentity; }   // DWARF h:62
        static const Im2dTransform& GetAspectCorrected() { return mgAspectCorrected; }
        static const Matrix33& GetAspectCorrectionMatrix()
        { return mgAspectRatioCorrection; }

    protected:
        static Im2dTransform mgDefault;
        static Im2dTransform mgIdentity;   // DWARF h:134
        static Im2dTransform mgAspectCorrected;
        static Matrix33 mgAspectRatioCorrection;
    };
}
