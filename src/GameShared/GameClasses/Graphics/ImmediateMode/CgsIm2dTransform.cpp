// CgsGraphics::Im2dTransform - the screen-space transform an Im2d batch renders through: the class statics and the
// aspect-correction setter. Transform / SetTransform / TransformByAspectRatio are header-inline in DWARF (CgsIm2dTransform.h).
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2dTransform.h"
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Numeric/CgsVPUConstantInitializers.h"   // CreateSwizzlePermuteVector; its eleven constants register at 0x82CD2B24..2B4C
namespace CgsGraphics
{
    // DWARF CgsIm2dTransform.h:228..:230. ARTIST sets them at 0x82C6C328, 0x82C6C368 and 0x82C6C3A8 (CRT slots 0x82CD2B50..58);
    // MovieClipInstance::Render reads all three (0x83011150, 0x830110D0, 0x83011160).
    CgsNumeric::VectorIntrinsic KV_IM2DTRANSFORMPERMUTECONST_LHSRIGHT      = CgsNumeric::CreateSwizzlePermuteVector(0, 1, 4, 4);
    CgsNumeric::VectorIntrinsic KV_IM2DTRANSFORMPERMUTECONST_LHSUP         = CgsNumeric::CreateSwizzlePermuteVector(2, 3, 4, 4);
    CgsNumeric::VectorIntrinsic KV_IM2DTRANSFORMPERMUTECONST_LHSOUTRIGHTUP = CgsNumeric::CreateSwizzlePermuteVector(0, 1, 4, 5);

    // DWARF's line table lists the .cpp's static definitions at :34, :42, :50, :51 (mgDefault, mgIdentity,
    // mgAspectCorrected, mgAspectRatioCorrection, header order); the first two are aggregate initialisers with
    // _cinit slots 0x82CD2B5C / 0x82CD2B60. ARTIST's start-up initializers 0x82C6C3E8..0x82C6C494 (mgDefault, 0x830112D0)
    // and 0x82C6C498..0x82C6C52C (mgIdentity, 0x83011180) store the four Vector4 members in order.
    Im2dTransform Im2dTransform::mgDefault =
    {
        rw::math::vpu::Vector4(-1.0f, 1.0f, 0.0f, 0.0f),   // mOriginXYZ
        rw::math::vpu::Vector4(2.0f, 0.0f, 0.0f, -2.0f),   // mRightUp
        rw::math::vpu::Vector4(0.0f, 0.0f, 0.0f, 0.0f),    // mColourShift
        rw::math::vpu::Vector4(1.0f, 1.0f, 1.0f, 1.0f)     // mColourScale
    };
    Im2dTransform Im2dTransform::mgIdentity =
    {
        rw::math::vpu::Vector4(0.0f, 0.0f, 0.0f, 0.0f),    // mOriginXYZ
        rw::math::vpu::Vector4(1.0f, 0.0f, 0.0f, 1.0f),    // mRightUp
        rw::math::vpu::Vector4(0.0f, 0.0f, 0.0f, 0.0f),    // mColourShift
        rw::math::vpu::Vector4(1.0f, 1.0f, 1.0f, 1.0f)     // mColourScale
    };
    Im2dTransform Im2dTransform::mgAspectCorrected;
    Im2dTransform::Matrix33 Im2dTransform::mgAspectRatioCorrection;

    // DecFIGS CgsIm2dTransform.cpp:59, ARTIST 0x827F98C0: keep the matrix, then bring the default transform through it.
    void Im2dTransform::SetAspectCorrectionMatrix(const Matrix33& lAspectRatioCorrection)
    {
        CGS_ASSERT_AT(IsValid(lAspectRatioCorrection), "IsValid(lAspectRatioCorrection)",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\ImmediateMode/CgsIm2dTransform.cpp", 61);
        mgAspectRatioCorrection = lAspectRatioCorrection;
        mgDefault.Transform(lAspectRatioCorrection, mgAspectCorrected);
    }
}
