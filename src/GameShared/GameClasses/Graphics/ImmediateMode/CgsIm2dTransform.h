#pragma once

#include "rw/math/vpu/types.h"
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"   // rw::math::fpu::Matrix33Template<float> (aspect-correction matrix)

// CgsGraphics::Im2dTransform - the screen-space transform an Im2d batch is rendered
// through: an origin + right/up basis (packed as Vector4s) plus a colour shift/scale.
// Layout/method set from the DecFIGS DWARF (CgsIm2dTransform.h). TransformByAspectRatio
// folds the current display aspect ratio into the transform in place.
namespace CgsGraphics
{
    struct Im2dTransform
    {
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

        void TransformByAspectRatio();
        static void SetAspectCorrectionMatrix(const rw::math::fpu::Matrix33Template<float>&);

        // ARTIST830112D0 and83011090; native callers use these shared transforms.
        static const Im2dTransform& GetDefault() { return mgDefault; }
        static const Im2dTransform& GetIdentity() { return mgIdentity; }   // DWARF h:62
        static const Im2dTransform& GetAspectCorrected() { return mgAspectCorrected; }
        static const rw::math::fpu::Matrix33Template<float>& GetAspectCorrectionMatrix()
        { return mgAspectRatioCorrection; }

    protected:
        static Im2dTransform mgDefault;
        static Im2dTransform mgIdentity;   // DWARF h:134
        static Im2dTransform mgAspectCorrected;
        static rw::math::fpu::Matrix33Template<float> mgAspectRatioCorrection;
    };
}
